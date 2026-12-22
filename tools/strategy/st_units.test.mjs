// STRATEGY's AI as units without a game: include\st_units.inc itself (the groups, an order's end, the lapse, the selection box and the
// click, the marks' orders, the dots), turned into JavaScript and run against the cases below.
//
//   node --test tools/strategy/st_units.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_units.amxx is compiled from. st_units.inc keeps to st_field.inc's subset (integers and bools, a division only as "(a) / b"):
// a stock it cannot turn fails the first test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_units.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_units.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_units.inc keeps to) into JavaScript: the defines become constants, the stocks functions, "(a) / b" a whole number. */
export function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^const\s+/, "").replace(/^bool:/, "").replace(/\[\]$/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  t = t.replace(/\(([^()]*)\) \/ (\w+)/g, "Math.floor(($1) / $2)");
  if (/[^/*]\/[^/*]/.test(t.replace(/Math\.floor\(\([^()]*\) \/ \w+\)/g, ""))) throw new Error("st_units.inc divides in a form this test cannot turn");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("st_units.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const R = toJs(fs.readFileSync(INC, "latin1"));

test("the include turns into JavaScript, every rule there", () => {
  for (const f of ["St_OrderKnown", "St_OrderLater", "St_OrderNeeds", "St_OrderDot", "St_MarkOrder", "St_GroupBit", "St_GroupSet",
    "St_GroupHas", "St_GroupFirst", "St_Abs", "St_OrderReached", "St_OrderEnd", "St_OrderAfter", "St_OrderLapsed", "St_OrderProgress",
    "St_RectHas", "St_PickBetter", "St_SelAfter", "St_SelMax", "St_OrderQueueRoom", "St_OrderStands", "St_OrderQueueTake"]) {
    assert.equal(typeof R[f], "function", f);
  }
  // the sheet's rows (STRATEGY.txt 14.3) and rcbot's objplan::OrderKind keep these numbers
  assert.deepEqual([R.ST_ORDER_MOVE, R.ST_ORDER_ATTACKMOVE, R.ST_ORDER_ATTACK, R.ST_ORDER_CAPTURE, R.ST_ORDER_DEFEND, R.ST_ORDER_HOLD,
    R.ST_ORDER_FOLLOW, R.ST_ORDER_BOARD, R.ST_ORDER_UNLOAD, R.ST_ORDER_BUILD, R.ST_ORDER_RELEASE, R.ST_ORDER_DRIVE], [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]);
  assert.equal(R.ST_ORDER_KINDS, 12);
  assert.equal(R.ST_UNIT_ANY, R.ST_UNIT_BOT | R.ST_UNIT_SOLDIER);
});

test("a mark with nothing selected takes free units only", () => {
  const { ST_ORDER_NONE: NONE, ST_ORDER_HOLD: HOLD, ST_ORDER_DEFEND: DEFEND, ST_ORDER_MOVE: MOVE, ST_ORDER_CAPTURE: CAPTURE } = R;
  for (const l of [R.ST_LOOSE_NOT, R.ST_LOOSE_MARK, R.ST_LOOSE_MODE, R.ST_LOOSE_ALL]) assert.equal(R.St_UnitFree(NONE, l), true, "no order: free");
  for (const o of [HOLD, DEFEND, MOVE, CAPTURE]) assert.equal(R.St_UnitFree(o, R.ST_LOOSE_NOT), false, "the commander's own order stands");
  assert.equal(R.St_UnitFree(HOLD, R.ST_LOOSE_MARK), true, "arrived where a mark sent it");
  for (const o of [MOVE, CAPTURE, DEFEND]) assert.equal(R.St_UnitFree(o, R.ST_LOOSE_MARK), false, "under way for a mark, or defending one");
  for (const o of [HOLD, DEFEND]) assert.equal(R.St_UnitFree(o, R.ST_LOOSE_MODE), true, "a new squad at its barracks");
  assert.equal(R.St_UnitFree(MOVE, R.ST_LOOSE_MODE), false, "on its way to the rally point");
  for (const o of [MOVE, HOLD]) assert.equal(R.St_UnitFree(o, R.ST_LOOSE_HELP), true, "who helps to build goes at once");
  assert.deepEqual([0, 1, 2, 7].map((n) => R.St_HelpMost(n)), [0, 1, 1, 4]);
  assert.deepEqual([-3, 0, 6, 64, 500].map(R.St_MarkSend), [0, 0, 6, 64, 64]);
});

test("ALL ATTACK takes everybody but the few who stay, and only when confirmed", () => {
  assert.equal(R.St_AllTakes(false, false, false, false, false), true);
  for (let i = 0; i < 5; i++) assert.equal(R.St_AllTakes(...[0, 1, 2, 3, 4].map((k) => k === i)), false, "who stays " + i);
  assert.equal(R.St_AllNow(false, -1, 5), false, "asked for the first time");
  assert.equal(R.St_AllNow(false, 0, 5), true);
  assert.equal(R.St_AllNow(false, 5, 5), true);
  assert.equal(R.St_AllNow(false, 6, 5), false, "too late: asked again");
  assert.equal(R.St_AllNow(true, -1, 5), true, "a window that asked by itself");
});

test("the kinds: build waits for a later pass (board and unload are M3's); release and hold need no place", () => {
  assert.equal(R.St_OrderKnown(0), false);
  assert.equal(R.St_OrderKnown(13), false);
  for (let k = 1; k <= 12; k++) assert.equal(R.St_OrderKnown(k), true, `kind ${k}`);
  assert.deepEqual([8, 9, 10].map(R.St_OrderLater), [false, false, true], "board and unload are live; build is later");
  assert.deepEqual([1, 2, 3, 4, 5, 6, 7, 11].map(R.St_OrderLater), Array(8).fill(false));
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_MOVE), 1);
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_DEFEND), 1);
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_UNLOAD), 1, "unload at a mark");
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_ATTACK), 2);
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_FOLLOW), 2);
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_BOARD), 2, "board a vehicle");
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_HOLD), 0);
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_RELEASE), 0);
});

test("the dots the side sees: red attack, green move, blue defend (st_radar's MARKS kinds)", () => {
  assert.equal(R.St_OrderDot(R.ST_ORDER_ATTACKMOVE), R.ST_DOT_ATTACK);
  assert.equal(R.St_OrderDot(R.ST_ORDER_ATTACK), R.ST_DOT_ATTACK);
  assert.equal(R.St_OrderDot(R.ST_ORDER_CAPTURE), R.ST_DOT_ATTACK);
  assert.equal(R.St_OrderDot(R.ST_ORDER_MOVE), R.ST_DOT_MOVE);
  assert.equal(R.St_OrderDot(R.ST_ORDER_DEFEND), R.ST_DOT_DEFEND);
  assert.equal(R.St_OrderDot(R.ST_ORDER_HOLD), R.ST_DOT_DEFEND);
  assert.equal(R.St_OrderDot(R.ST_ORDER_FOLLOW), R.ST_DOT_NONE, "a follower's point is a player: no dot");
  assert.equal(R.St_OrderDot(R.ST_ORDER_RELEASE), R.ST_DOT_NONE);
  assert.equal(R.St_OrderDot(R.ST_ORDER_NONE), R.ST_DOT_NONE);
  assert.deepEqual([R.ST_DOT_ATTACK, R.ST_DOT_MOVE, R.ST_DOT_DEFEND, R.ST_DOT_ORDER], [1, 2, 3, 4], "the client's MARK_* numbers");
});

test("a mark orders the selection: attack a building, capture a zone not held, else attack-move; move; defend", () => {
  assert.equal(R.St_MarkOrder(1, true, true), R.ST_ORDER_ATTACK, "a building at the mark comes first");
  assert.equal(R.St_MarkOrder(1, false, true), R.ST_ORDER_CAPTURE);
  assert.equal(R.St_MarkOrder(1, false, false), R.ST_ORDER_ATTACKMOVE);
  assert.equal(R.St_MarkOrder(2, true, true), R.ST_ORDER_MOVE);
  assert.equal(R.St_MarkOrder(3, false, false), R.ST_ORDER_DEFEND);
  assert.equal(R.St_MarkOrder(4, false, false), R.ST_ORDER_NONE, "an order mark orders nothing");
  assert.equal(R.St_MarkOrder(5, false, false), R.ST_ORDER_NONE, "nor a rally mark");
  assert.equal(R.St_MarkOrder(0, false, false), R.ST_ORDER_NONE);
});

test("groups: 1 to 9 as bits, a unit in several", () => {
  assert.equal(R.St_GroupBit(1), 1);
  assert.equal(R.St_GroupBit(9), 256);
  assert.equal(R.St_GroupBit(0), 0);
  assert.equal(R.St_GroupBit(10), 0);
  let m = 0;
  m = R.St_GroupSet(m, 3, true);
  m = R.St_GroupSet(m, 7, true);
  assert.equal(R.St_GroupHas(m, 3), true);
  assert.equal(R.St_GroupHas(m, 7), true);
  assert.equal(R.St_GroupHas(m, 4), false);
  assert.equal(R.St_GroupFirst(m), 3);
  m = R.St_GroupSet(m, 3, false);
  assert.equal(R.St_GroupHas(m, 3), false);
  assert.equal(R.St_GroupFirst(m), 7);
  assert.equal(R.St_GroupSet(m, 12, true), m, "no such group: unchanged");
  assert.equal(R.St_GroupSet(m, 0, false), m);
  assert.equal(R.St_GroupHas(m, 0), false);
  assert.equal(R.St_GroupFirst(0), 0);
  // a commander's Ctrl+5 over units already in 5 and 6 leaves 6
  assert.equal(R.St_GroupSet(R.St_GroupSet(R.St_GroupBit(5) | R.St_GroupBit(6), 5, false), 5, true), R.St_GroupBit(5) | R.St_GroupBit(6));
});

test("an order to a point is reached within 96 across the floor and 128 up or down", () => {
  assert.equal(R.St_OrderReached(0, 0, 0), true);
  assert.equal(R.St_OrderReached(96, 0, 0), true);
  assert.equal(R.St_OrderReached(97, 0, 0), false);
  assert.equal(R.St_OrderReached(67, 67, 36), true, "a body's middle over a floor point");
  assert.equal(R.St_OrderReached(68, 68, 0), false, "96 is a circle, not a square");
  assert.equal(R.St_OrderReached(0, 0, 129), false, "a floor above or below");
  assert.equal(R.St_OrderReached(0, 0, -128), true);
});

test("when an order ends by itself (STRATEGY.txt 14.5)", () => {
  const O = R;
  assert.equal(R.St_OrderEnd(O.ST_ORDER_MOVE, true, false, 0, 1), O.ST_END_DONE);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_MOVE, false, false, 0, 1), 0);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_ATTACKMOVE, true, false, 0, 1), O.ST_END_DONE);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_ATTACK, true, false, 0, 1), 0, "standing by it is not enough: it must fall");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_ATTACK, false, true, 0, 1), O.ST_END_DONE);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_CAPTURE, true, false, 0, 1), 0, "in the zone, not yet held");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_CAPTURE, true, false, 2, 1), 0, "held by the other side");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_CAPTURE, false, false, 1, 1), O.ST_END_DONE);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_CAPTURE, false, false, 0, 0), 0, "a unit of no side never holds");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_CAPTURE, false, true, 0, 1), O.ST_END_LOST, "no such zone");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_DEFEND, true, false, 1, 1), 0, "defend holds until told");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_HOLD, true, true, 1, 1), 0);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_FOLLOW, true, false, 0, 1), 0);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_FOLLOW, false, true, 0, 1), O.ST_END_LOST, "the player died or left");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_BOARD, false, true, 0, 1), O.ST_END_LOST);
  assert.equal(R.St_OrderEnd(O.ST_ORDER_BOARD, true, false, 0, 1), 0, "boarding ends when the plugin seats it, not by reaching a point");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_UNLOAD, true, false, 0, 1), O.ST_END_DONE, "out of its vehicle");
  assert.equal(R.St_OrderEnd(O.ST_ORDER_UNLOAD, false, false, 0, 1), 0, "still riding to the point");
});

test("after a done order the unit holds there; a captured zone is defended; a lost follow goes back to its own play", () => {
  assert.equal(R.St_OrderAfter(R.ST_ORDER_MOVE, R.ST_END_DONE), R.ST_ORDER_HOLD);
  assert.equal(R.St_OrderAfter(R.ST_ORDER_ATTACKMOVE, R.ST_END_DONE), R.ST_ORDER_HOLD);
  assert.equal(R.St_OrderAfter(R.ST_ORDER_ATTACK, R.ST_END_DONE), R.ST_ORDER_HOLD);
  assert.equal(R.St_OrderAfter(R.ST_ORDER_CAPTURE, R.ST_END_DONE), R.ST_ORDER_DEFEND);
  assert.equal(R.St_OrderAfter(R.ST_ORDER_FOLLOW, R.ST_END_LOST), R.ST_ORDER_NONE);
  assert.equal(R.St_OrderAfter(R.ST_ORDER_UNLOAD, R.ST_END_DONE), R.ST_ORDER_HOLD, "unloaded: it holds where it got out");
  assert.equal(R.St_OrderAfter(R.ST_ORDER_BOARD, R.ST_END_DONE), R.ST_ORDER_NONE, "seated: it rides (rcbot CHANGE 31)");
  for (const reason of [R.ST_END_REPLACED, R.ST_END_RELEASED, R.ST_END_LAPSED, R.ST_END_DIED, R.ST_END_LOST]) {
    assert.equal(R.St_OrderAfter(R.ST_ORDER_MOVE, reason), R.ST_ORDER_NONE, `reason ${reason}`);
  }
});

test("the lapse: st_order_timeout seconds without progress, never while holding", () => {
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_MOVE, false, 179, 180), false);
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_MOVE, false, 180, 180), true);
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_MOVE, true, 999, 180), false, "standing at its point");
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_DEFEND, true, 999, 180), false, "a defender at its post holds for ever");
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_UNLOAD, false, 999, 180), false, "an unload waits for its driver");
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_BOARD, false, 180, 180), true, "a unit that never reaches its vehicle lets go");
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_DEFEND, false, 200, 180), true, "one that never got there lapses");
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_HOLD, false, 999, 180), false);
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_FOLLOW, false, 999, 180), false);
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_CAPTURE, false, 999, 0), false, "timeout 0: never");
  // progress: 64 nearer than the best so far
  assert.equal(R.St_OrderProgress(-1, 5000), true, "the first look is progress");
  assert.equal(R.St_OrderProgress(5000, 4937), false);
  assert.equal(R.St_OrderProgress(5000, 4936), true);
  assert.equal(R.St_OrderProgress(5000, 6000), false, "walking away is none");
  // a unit stuck behind a wall: it never comes 64 nearer, so it lapses at 180 s
  let best = -1, last = 0;
  const walk = [3000, 2990, 2985, 2990, 2988, 2987];
  walk.forEach((d, s) => { if (R.St_OrderProgress(best, d)) { best = d; last = s * 60; } });
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_MOVE, false, 5 * 60 - last, 180), true);
});

test("the selection box: a floor rectangle, its corners in either order, its edges in it", () => {
  assert.equal(R.St_RectHas(0, 0, -100, -100, 100, 100), true);
  assert.equal(R.St_RectHas(0, 0, 100, 100, -100, -100), true, "dragged up and left");
  assert.equal(R.St_RectHas(0, 0, 100, -100, -100, 100), true, "dragged down and left");
  assert.equal(R.St_RectHas(100, -100, -100, -100, 100, 100), true, "an edge");
  assert.equal(R.St_RectHas(101, 0, -100, -100, 100, 100), false);
  assert.equal(R.St_RectHas(0, -101, -100, -100, 100, 100), false);
  assert.equal(R.St_RectHas(5, 5, 5, 5, 5, 5), true, "a box of no size is its point");
  assert.equal(R.St_RectHas(-20000, 31000, -32768, -32768, 32767, 32767), true, "select all");
});

test("a click picks the nearest unit within 96, none farther", () => {
  assert.equal(R.St_PickBetter(10, 0, -1), true);
  assert.equal(R.St_PickBetter(96, 0, -1), true);
  assert.equal(R.St_PickBetter(97, 0, -1), false);
  assert.equal(R.St_PickBetter(70, 70, -1), false);
  assert.equal(R.St_PickBetter(10, 10, 100), false, "200 is not nearer than 100");
  assert.equal(R.St_PickBetter(5, 5, 100), true);
  // three units round a click at the origin: the second is picked
  let best = -1, pick = -1;
  [[50, 40], [-20, 10], [90, 90]].forEach(([dx, dy], i) => { if (R.St_PickBetter(dx, dy, best)) { best = dx * dx + dy * dy; pick = i; } });
  assert.equal(pick, 1);
});

test("selection modes: replace, Shift adds, Ctrl+click toggles; st_select_max held to the table", () => {
  const { ST_SEL_REPLACE: REP, ST_SEL_ADD: ADD, ST_SEL_TOGGLE: TOG } = R;
  assert.deepEqual([[false, false], [false, true], [true, false], [true, true]].map(([w, h]) => R.St_SelAfter(w, h, REP)), [false, true, false, true]);
  assert.deepEqual([[false, false], [false, true], [true, false], [true, true]].map(([w, h]) => R.St_SelAfter(w, h, ADD)), [false, true, true, true]);
  assert.deepEqual([[false, false], [false, true], [true, false], [true, true]].map(([w, h]) => R.St_SelAfter(w, h, TOG)), [false, true, true, false]);
  assert.equal(R.St_SelMax(32, 64), 32);
  assert.equal(R.St_SelMax(500, 64), 64);
  assert.equal(R.St_SelMax(0, 64), 1);
  assert.equal(R.St_SelMax(-5, 64), 1);
});

// ---- AI drivers (STRATEGY.txt 8.10.10): a unit at the wheel drives its vehicle through reTS's pilot -----------------------------

test("drive: a target order like board, shown as an order dot, lost with its vehicle, holding at the wheel once seated", () => {
  assert.equal(R.St_OrderLater(R.ST_ORDER_DRIVE), false, "live now");
  assert.equal(R.St_OrderNeeds(R.ST_ORDER_DRIVE), 2, "a vehicle");
  assert.equal(R.St_OrderDot(R.ST_ORDER_DRIVE), R.ST_DOT_ORDER);
  assert.equal(R.St_OrderEnd(R.ST_ORDER_DRIVE, false, true, 0, 1), R.ST_END_LOST, "the vehicle gone, a wreck or taken");
  assert.equal(R.St_OrderEnd(R.ST_ORDER_DRIVE, true, false, 0, 1), 0, "it ends when the plugin seats it, not by reaching a point");
  assert.equal(R.St_OrderAfter(R.ST_ORDER_DRIVE, R.ST_END_DONE), R.ST_ORDER_HOLD, "at the wheel it holds: the vehicle stands");
  assert.equal(R.St_OrderAfter(R.ST_ORDER_DRIVE, R.ST_END_LOST), R.ST_ORDER_NONE);
  assert.equal(R.St_OrderLapsed(R.ST_ORDER_DRIVE, false, 180, 180), true, "a unit that never reaches the wheel lets go");
});

test("a driver keeps its wheel for every order to a point or a target; release, board and build put it out", () => {
  for (const k of [R.ST_ORDER_MOVE, R.ST_ORDER_ATTACKMOVE, R.ST_ORDER_ATTACK, R.ST_ORDER_CAPTURE, R.ST_ORDER_DEFEND, R.ST_ORDER_HOLD,
    R.ST_ORDER_FOLLOW, R.ST_ORDER_UNLOAD, R.ST_ORDER_DRIVE]) assert.equal(R.St_DriveKeeps(k), true, `kind ${k}`);
  for (const k of [R.ST_ORDER_NONE, R.ST_ORDER_RELEASE, R.ST_ORDER_BOARD, R.ST_ORDER_BUILD, 13]) assert.equal(R.St_DriveKeeps(k), false, `kind ${k}`);
});

test("how near its point a driver's vehicle stops", () => {
  assert.equal(R.St_DriveArrive(R.ST_ORDER_ATTACK, 0, true), R.ST_DRIVE_STANDOFF, "a tank stands off and shells it");
  assert.equal(R.St_DriveArrive(R.ST_ORDER_ATTACK, 0, false), R.ST_DRIVE_CLOSE, "an APC or a truck closes in for its MG");
  assert.ok(R.ST_DRIVE_STANDOFF < 6000, "within the tank gunner's reach (rcbot VEH_CANNON_RANGE)");
  assert.equal(R.St_DriveArrive(R.ST_ORDER_CAPTURE, 1408, false), Math.floor((1408 * 2) / 5), "two fifths into a field zone");
  assert.equal(R.St_DriveArrive(R.ST_ORDER_CAPTURE, 300, false), 200, "never nearer than 200");
  assert.equal(R.St_DriveArrive(R.ST_ORDER_MOVE, 0, true), R.ST_DRIVE_REACH - 40);
  assert.ok(R.St_DriveArrive(R.ST_ORDER_MOVE, 0, true) < R.ST_DRIVE_REACH, "it stops inside the reach that ends a move");
  assert.ok(R.St_DriveArrive(R.ST_ORDER_UNLOAD, 0, false) < R.ST_UNLOAD_REACH, "it stops inside the reach where its passengers get out");
  assert.equal(R.St_DriveArrive(R.ST_ORDER_FOLLOW, 0, false), R.ST_DRIVE_REFOLLOW);
  assert.equal(R.St_DriveArrive(R.ST_ORDER_DEFEND, 0, false), 320);
});

test("a driver's order by its pilot's state (reTS's vuser4)", () => {
  assert.deepEqual([R.ST_PILOT_OFF, R.ST_PILOT_DRIVE, R.ST_PILOT_ARRIVED, R.ST_PILOT_HOLD, R.ST_PILOT_STUCK, R.ST_PILOT_NOWAY], [0, 1, 2, 3, 4, 5],
    "h9_vehicle_drive.h's PILOT_* numbers");
  for (const k of [R.ST_ORDER_MOVE, R.ST_ORDER_ATTACKMOVE, R.ST_ORDER_UNLOAD]) {
    assert.equal(R.St_DriveEnd(k, R.ST_PILOT_ARRIVED), R.ST_END_DONE, `kind ${k} arrived`);
    assert.equal(R.St_DriveEnd(k, R.ST_PILOT_DRIVE), 0, `kind ${k} on its way`);
    assert.equal(R.St_DriveEnd(k, R.ST_PILOT_STUCK), R.ST_END_LAPSED, `kind ${k} stuck`);
    assert.equal(R.St_DriveEnd(k, R.ST_PILOT_NOWAY), R.ST_END_LAPSED, `kind ${k} no way`);
  }
  assert.equal(R.St_DriveEnd(R.ST_ORDER_ATTACK, R.ST_PILOT_ARRIVED), 0, "an attack ends when its target falls");
  assert.equal(R.St_DriveEnd(R.ST_ORDER_CAPTURE, R.ST_PILOT_ARRIVED), 0, "a capture when the zone is held");
  assert.equal(R.St_DriveEnd(R.ST_ORDER_DEFEND, R.ST_PILOT_STUCK), 0, "a defend or a hold never ends by itself");
  assert.equal(R.St_DriveEnd(R.ST_ORDER_HOLD, R.ST_PILOT_NOWAY), 0);
});

test("the wheels: a free driver's seat of a standing vehicle kept for nobody, within the side's cap", () => {
  assert.equal(R.St_DriveSeatFree(0, 0, 0), true);
  assert.equal(R.St_DriveSeatFree(1, 0, 0), false, "the driver's seat taken (iuser2 bit 1)");
  assert.equal(R.St_DriveSeatFree(6, 0, 0), true, "other seats taken leave the wheel free");
  assert.equal(R.St_DriveSeatFree(0, 7, 0), false, "the command truck is kept for its commander (iuser4)");
  assert.equal(R.St_DriveSeatFree(0, -1, 0), false, "kept for nobody at all");
  assert.equal(R.St_DriveSeatFree(0, 0, 1), false, "a wreck");
  assert.equal(R.St_DriveRoom(0, 6), true);
  assert.equal(R.St_DriveRoom(5, 6), true);
  assert.equal(R.St_DriveRoom(6, 6), false, "st_ai_drivers reached");
  assert.equal(R.St_DriveRoom(0, 0), false, "st_ai_drivers 0: no AI drives");
});

test("the queue (14.3): Shift adds to the end, without Shift an order replaces the queue", () => {
  assert.deepEqual([-1, 0, 1, 4, 8, 9, 100].map(R.St_OrderQueueRoom), [0, 0, 1, 4, 8, 8, 8]);
  const M = R.ST_ORDER_MOVE, AM = R.ST_ORDER_ATTACKMOVE, D = R.ST_ORDER_DEFEND, H = R.ST_ORDER_HOLD, F = R.ST_ORDER_FOLLOW, N = R.ST_ORDER_NONE;
  const room = R.St_OrderQueueRoom(4);
  // without Shift, or with no room: at once, whatever waits
  assert.equal(R.St_OrderQueueTake(false, room, M, 2, M), R.ST_QUEUE_NOW);
  assert.equal(R.St_OrderQueueTake(true, 0, M, 0, N), R.ST_QUEUE_NOW, "st_order_queue 0: Shift is a plain order");
  // a running order that ends: Shift waits behind it
  assert.equal(R.St_OrderQueueTake(true, room, M, 0, N), R.ST_QUEUE_ADD);
  assert.equal(R.St_OrderQueueTake(true, room, R.ST_ORDER_ATTACK, 3, AM), R.ST_QUEUE_ADD);
  assert.equal(R.St_OrderQueueTake(true, room, R.ST_ORDER_DRIVE, 0, N), R.ST_QUEUE_ADD, "drive, then drive somewhere");
  assert.equal(R.St_OrderQueueTake(true, room, R.ST_ORDER_BOARD, 0, N), R.ST_QUEUE_ADD, "board, then unload at a point");
  // full: refused
  assert.equal(R.St_OrderQueueTake(true, room, M, 4, M), R.ST_QUEUE_FULL);
  // nothing that ends runs (idle, holding after a done move, defending, following): at once
  for (const cur of [N, D, H, F, R.ST_ORDER_RELEASE]) assert.equal(R.St_OrderQueueTake(true, room, cur, 0, N), R.ST_QUEUE_NOW, "current " + cur);
  // a standing order last in the queue is replaced, never waited behind (it would never end)
  assert.equal(R.St_OrderQueueTake(true, room, M, 2, D), R.ST_QUEUE_LAST);
  assert.equal(R.St_OrderQueueTake(true, room, M, 4, H), R.ST_QUEUE_LAST, "full, but the last one is replaced");
  // what ends by itself does not stand; what holds does
  for (const k of [M, AM, R.ST_ORDER_ATTACK, R.ST_ORDER_CAPTURE, R.ST_ORDER_BOARD, R.ST_ORDER_UNLOAD, R.ST_ORDER_DRIVE]) assert.equal(R.St_OrderStands(k), false, "kind " + k);
  // a done order is followed by a standing one (St_OrderAfter), so a unit that arrived takes the next Shift order at once
  assert.equal(R.St_OrderStands(R.St_OrderAfter(M, R.ST_END_DONE)), true);
  assert.equal(R.St_OrderStands(R.St_OrderAfter(R.ST_ORDER_CAPTURE, R.ST_END_DONE)), true);
});

test("STUCK: told again after 4 s, sent round what is there four times, let go after 25 s", () => {
  let helps = 0; const said = [];
  for (let t = 0; t <= 25; t++) { const h = R.St_StuckHelp(t, helps); if (h !== R.ST_STUCK_WAIT) { said.push([t, h]); helps++; } }
  assert.deepEqual(said, [[4, R.ST_STUCK_AGAIN], [7, R.ST_STUCK_ROUND], [11, R.ST_STUCK_ROUND], [15, R.ST_STUCK_ROUND], [19, R.ST_STUCK_ROUND], [25, R.ST_STUCK_NO]]);
  const turns = [0, 1, 2, 3, 4, 5].map((i) => R.St_RoundTurn(2, i));
  assert.deepEqual(turns, [50, -50, 90, -90, 130, -130]);
  assert.equal(R.St_RoundTurn(3, 0), -50, "the next try begins on the other side");
});

test("a soldier mans a turret's gun only where the DLL can seat it, the seat is the gunner's and nobody has it", () => {
  const G = (o = {}) => { const s = { can: true, gunner: true, flies: false, taken: 1, man: 0, ...o }; return !!R.St_SoldierGun(s.can, s.gunner, s.flies, s.taken, s.man); };
  assert.equal(G(), true, "a person drives, the gun is free");
  assert.deepEqual([{ can: false }, { gunner: false }, { flies: true }, { taken: 3 }, { man: 700 }].map(G), [false, false, false, false, false]);
  assert.equal(G({ taken: 0b11111101 }), true, "an APC full of passengers still takes one at its gun");
});

test("an AI pilot who flies: what he does with an order, when he goes home, when he leaves again", () => {
  const M = (k, o = {}) => R.St_FlyMode(R["ST_ORDER_" + k], !!o.gun, !!o.there, !!o.pad);
  for (const k of ["ATTACK", "ATTACKMOVE", "CAPTURE", "DEFEND"]) {
    assert.equal(M(k), R.ST_FLY_CIRCLE, k); assert.equal(M(k, { gun: true }), R.ST_FLY_ATTACK, k);
  }
  assert.equal(M("MOVE"), R.ST_FLY_GO);
  assert.equal(M("MOVE", { pad: true }), R.ST_FLY_PAD);
  assert.equal(M("UNLOAD"), R.ST_FLY_LAND);
  assert.equal(M("UNLOAD", { pad: true }), R.ST_FLY_PAD);
  assert.equal(M("FOLLOW"), R.ST_FLY_GO);
  assert.equal(M("HOLD", { there: true }), R.ST_FLY_STAY);
  assert.equal(M("HOLD"), R.ST_FLY_GO, "held far from where the hold is (he was on the pad)");
  assert.equal(R.St_FlyHome(34, 35, -1), true);
  assert.equal(R.St_FlyHome(35, 35, -1), false);
  assert.equal(R.St_FlyHome(100, 35, 0), true, "the rockets are out");
  assert.equal(R.St_FlyHome(1, 0, 0), false, "switched off");
  assert.equal(R.St_FlyServed(100, false, 3), true);
  assert.equal(R.St_FlyServed(100, true, 30), false, "still loading");
  assert.equal(R.St_FlyServed(50, false, 89), false);
  assert.equal(R.St_FlyServed(50, true, 90), true, "nobody repairs there: on with it");
  assert.equal(R.St_FlyWaits(2, 24), true);
  assert.equal(R.St_FlyWaits(2, 25), false);
  assert.equal(R.St_FlyWaits(0, 0), false);
  assert.equal(R.St_FlySettles(0), true, "a person has just climbed in");
  assert.equal(R.St_FlySettles(4), true);
  assert.equal(R.St_FlySettles(5), false);
  assert.equal(R.St_FlySettles(-1), false, "no person did");
});

test("a player's own few while the AI commands: at most st_ai_own_orders, near, nobody else's, no guard, nobody in a seat", () => {
  const own = (o = {}) => R.St_OwnOrder(o.mine ?? false, o.others ?? false, o.guard ?? false, o.seated ?? false, o.count ?? 0, o.most ?? 4, o.dist ?? 200);
  assert.equal(own(), R.ST_OWN_OK);
  assert.equal(own({ count: 4 }), R.ST_OWN_FULL);
  assert.equal(own({ count: 4, mine: true }), R.ST_OWN_OK, "one that is the player's already takes the next order");
  assert.equal(own({ others: true }), R.ST_OWN_OTHER);
  assert.equal(own({ guard: true }), R.ST_OWN_GUARD);
  assert.equal(own({ seated: true }), R.ST_OWN_SEAT);
  assert.equal(own({ dist: 1201 }), R.ST_OWN_FAR);
  assert.equal(own({ most: 0 }), R.ST_OWN_OFF);
});
