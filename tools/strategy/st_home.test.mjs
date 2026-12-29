// Who is sent to his own side's base, and when: include\st_home.inc itself, turned into JavaScript (st_units.test.mjs's toJs would do the
// same) and played through the ways a player gets a side.
//
//   node --test tools/strategy/st_home.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (p) => fs.readFileSync(p, "latin1").replace(/\r\n/g, "\n");
const INC = [path.join(ROOT, "src", "include", "st_home.inc"), path.join(ROOT, "H9XASH/ts/addons/amxmodx/scripting/include/st_home.inc")].find((p) => fs.existsSync(p));
const js = read(INC).replace(/\/\/.*$/gm, "").replace(/^#define (\w+)\s+(-?[\d.]+)\s*$/gm, "const $1 = $2;").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, n, a) => `function ${n}(${a.replace(/bool:/g, "")})`);
assert.ok(!/\bstock\b|bool:|Float:/.test(js), "the include holds something this test cannot turn into JavaScript");
const R = new Function("const St_Sides = () => 2;\n" + js + "\nreturn { St_HomeNeed, St_HomeKeep, ST_HOME_FAR, ST_HOME_WAIT, ST_HOME_OK, ST_HOME_SEND, St_StuckStep, St_StuckWatch, St_StuckRing, ST_STUCK_RINGS, ST_STUCK_AT };")();

// rustwater's bases: side 1 at y -22300, side 2 at +22400; a player is where he is until he is sent
const BASE = { 1: -22300, 2: 22400 };
function player(y) {
  const p = { y, side: 0, home: 0, alive: true, still: false, sent: 0 };
  p.look = (lobby = true) => {
    const alive = p.alive && !p.waits;
    p.home = R.St_HomeKeep(p.side, p.home, alive, lobby || !!p.waits);
    const r = R.St_HomeNeed(p.side, p.home, alive, p.still, p.side ? Math.abs(p.y - BASE[p.side]) : -1);
    if (r === R.ST_HOME_OK) p.home = p.side;
    if (r === R.ST_HOME_SEND) { p.home = 0; p.y = BASE[p.side]; p.sent++; }
    return r;
  };
  return p;
}

test("a bot that came in without a side at the MSR base and becomes an Insurgent goes to the Insurgents' base, once", () => {
  const b = player(BASE[1]);
  assert.equal(b.look(), R.ST_HOME_WAIT, "no side yet: left alone");
  b.side = 2;
  assert.equal(b.look(), R.ST_HOME_SEND);
  assert.equal(b.y, BASE[2]);
  assert.equal(b.look(), R.ST_HOME_OK);
  b.y = 0;   // walks out of his base
  for (let i = 0; i < 5; i++) assert.equal(b.look(i < 2), R.ST_HOME_WAIT);
  assert.equal(b.sent, 1);
});

test("one who already stands in his base stays where he is", () => {
  const b = player(BASE[1] + 900); b.side = 1;
  assert.equal(b.look(), R.ST_HOME_OK);
  assert.equal(b.y, BASE[1] + 900);
});

test("a side change, in the lobby and in play, sends him over; a late joiner too", () => {
  for (const lobby of [true, false]) {
    const p = player(BASE[1]); p.side = 1; p.look(lobby); p.side = 2;
    assert.equal(p.look(lobby), R.ST_HOME_SEND);
    p.side = 1;
    assert.equal(p.look(lobby), R.ST_HOME_SEND);
  }
});

test("a death: before play the new body is looked at again, in play it is the wave's business", () => {
  const p = player(BASE[1]); p.side = 1; p.look();
  p.alive = false; assert.equal(p.look(), R.ST_HOME_WAIT); p.alive = true; p.y = BASE[2];
  assert.equal(p.look(), R.ST_HOME_SEND);
  assert.equal(p.look(), R.ST_HOME_OK);
  p.alive = false; p.look(false); p.alive = true; p.y = 0;   // a medic's revive, a barracks far out
  assert.equal(p.look(false), R.ST_HOME_WAIT);
});

test("one who comes in as play starts waits hidden in the wrong base and is looked at when the wave takes him", () => {
  const p = player(BASE[1]); p.side = 2; p.look();
  assert.equal(p.sent, 1);
  p.y = BASE[1]; p.waits = true;   // the match mode spawns him again and keeps him out of the round
  for (let i = 0; i < 3; i++) assert.equal(p.look(false), R.ST_HOME_WAIT);
  p.waits = false;
  assert.equal(p.look(false), R.ST_HOME_SEND);
  assert.equal(p.look(false), R.ST_HOME_OK);
  assert.equal(p.look(false), R.ST_HOME_WAIT, "once");
});

test("in a vehicle he is left alone until he is out; dead he waits; a map without spots changes nothing", () => {
  const p = player(BASE[1]); p.side = 2; p.still = true;
  assert.equal(p.look(false), R.ST_HOME_WAIT); p.still = false;
  assert.equal(p.look(false), R.ST_HOME_SEND);
  assert.equal(R.St_HomeNeed(2, 0, false, false, 40000), R.ST_HOME_WAIT);
  assert.equal(R.St_HomeNeed(2, 0, true, false, -1), R.ST_HOME_OK);
  assert.equal(R.St_HomeNeed(2, 0, true, false, R.ST_HOME_FAR), R.ST_HOME_OK);
  assert.equal(R.St_HomeNeed(2, 0, true, false, R.ST_HOME_FAR + 1), R.ST_HOME_SEND);
  assert.equal(R.St_HomeNeed(3, 0, true, false, 40000), R.ST_HOME_WAIT);
});

test("ts_strategy asks these rules twice a second", () => {
  const s = read([path.join(ROOT, "src", "ts_strategy.sma"), path.join(ROOT, "H9XASH/ts/addons/amxmodx/scripting/ts_strategy.sma")].find((p) => fs.existsSync(p)));
  assert.match(s, /public task_foes\(\)\n\{[^}]*\}\n\thome_update\(\);/);
  assert.match(s, /St_HomeNeed\(side, g_home\[id\], alive, pev\(id, pev_movetype\) == MOVETYPE_NOCLIP, near\)/);
  assert.match(s, /waits = alive && g_phase == ST_PHASE_PLAY && !tsm_in_play\(id\);/);
});

test("a body inside something is put beside it after three seconds, one that gets on is left alone", () => {
  let n = 0;
  for (let i = 0; i < 5; i++) n = R.St_StuckStep(n, true, false);
  assert.ok(n < R.ST_STUCK_AT);
  assert.equal(R.St_StuckStep(n, true, false), R.ST_STUCK_AT);
  assert.equal(R.St_StuckStep(n, true, true), 0);
  assert.equal(R.St_StuckStep(n, false, false), 0);
});

test("a rescue that did not help looks a step further out each time", () => {
  let ring = R.St_StuckRing(0, false);
  assert.equal(ring, 0);
  for (let i = 1; i <= R.ST_STUCK_RINGS; i++) assert.equal((ring = R.St_StuckRing(ring, true)), i);
  assert.equal(R.St_StuckRing(ring, true), R.ST_STUCK_RINGS);
  assert.equal(R.St_StuckRing(ring, false), 0, "somewhere else, or long after");
});

test("nobody seated, in the command view, held by a freeze or flying is ever moved", () => {
  assert.equal(R.St_StuckWatch(true, false, false, false), true);
  assert.equal(R.St_StuckWatch(true, true, false, false), false, "in a seat");
  assert.equal(R.St_StuckWatch(true, false, true, false), false, "in the command view");
  assert.equal(R.St_StuckWatch(true, false, false, true), false, "the countdown's freeze");
  assert.equal(R.St_StuckWatch(false, false, false, false), false, "no walking body");
});

test("one the match mode puts back as play starts is sent again", () => {
  const p = player(BASE[1]); p.side = 2;
  assert.equal(p.look(), R.ST_HOME_SEND);
  p.y = BASE[1];
  assert.equal(p.look(false), R.ST_HOME_SEND);
  assert.equal(p.look(false), R.ST_HOME_OK);
  assert.equal(p.sent, 2);
});

test("one a wave puts at a held zone in play is not carried back to the base", () => {
  const p = player(0); p.side = 1; p.waits = true;
  p.look(false);
  assert.equal(p.home, 0, "a hidden body that waits for its wave has no place");
  p.waits = false;
  p.home = p.side;   // ts_strategy, tsm_armed: where the wave puts him is his place
  for (let i = 0; i < 5; i++) assert.equal(p.look(false), R.ST_HOME_WAIT);
  assert.equal(p.sent, 0);
  p.side = 2;
  assert.equal(p.look(false), R.ST_HOME_SEND, "a new side is a new base");
});
