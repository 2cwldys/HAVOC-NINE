// Strategy's combat shielding without a game: include\st_shield.inc itself, turned into JavaScript.
//
//   node --test tools/strategy/st_shield.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const SCR = path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting");
const read = (...p) => fs.readFileSync(p.find((q) => fs.existsSync(q)), "latin1").replace(/\r\n/g, "\n");
const inc = read(path.join(ROOT, "src", "include", "st_shield.inc"), path.join(SCR, "include", "st_shield.inc"));
const R = toJs(inc.replace(/\/\*[\s\S]*?\*\//g, "").replace(/^native .*$/gm, ""));

test("when it may be switched", () => {
  const may = (o = {}) => { const s = { here: true, alive: true, has: true, seat: false, mech: false, busy: false, ...o }; return R.St_ShieldMay(s.here, s.alive, s.has, s.seat, s.mech, s.busy); };
  assert.equal(may(), R.ST_SHM_OK);
  assert.equal(may({ has: false }), R.ST_SHM_NONE);
  assert.equal(may({ alive: false }), R.ST_SHM_DEAD);
  assert.equal(may({ seat: true }), R.ST_SHM_SEAT, "a driver is never protected twice");
  assert.equal(may({ mech: true }), R.ST_SHM_MECH);
  assert.equal(may({ busy: true }), R.ST_SHM_BUSY);
  assert.equal(may({ here: false, has: false }), R.ST_SHM_OFF);
});

test("the price: in play only, and a short pool keeps nobody from spawning", () => {
  assert.equal(R.St_ShieldPrice(true, 75, 75), 75);
  assert.equal(R.St_ShieldPrice(true, 75, 74), -1, "he spawns without it");
  assert.equal(R.St_ShieldPrice(false, 75, 0), 0);
  assert.equal(R.St_ShieldPrice(true, 0, 0), 0);
});

test("the points come back slowly after the wait, up to what was bought, and never from nothing", () => {
  const back = (pts, quiet) => R.St_ShieldBack(pts, 1500, quiet, 80, 50, 5);   // 150 points, 8 s, 5 a second, a look every half second
  assert.equal(back(700, 79), 700);
  assert.equal(back(700, 80), 725);
  assert.equal(back(1490, 500), 1500);
  assert.equal(back(0, 500), 0, "a destroyed one stays destroyed");
  assert.equal(R.St_ShieldBack(700, 1500, 500, 80, 0, 5), 700, "st_shield_recharge 0");
  let p = 10, n = 0;
  while (p < 1500) { p = back(p, 500); n++; }
  assert.ok(n >= 59 && n <= 60, "about 30 seconds from the last point to a full one");
});

test("the sides' colours and the bots' share", () => {
  assert.equal(R.St_ShieldColour(1), R.ST_SHC_BLUE);
  assert.equal(R.St_ShieldColour(2), R.ST_SHC_YELLOW);
  assert.equal(R.St_ShieldBot(true, 25, 24), true);
  assert.equal(R.St_ShieldBot(true, 25, 25), false);
  assert.equal(R.St_ShieldBot(false, 100, 0), false);
});

test("the research has the same number, name and price wherever it is written", () => {
  const src = (n) => read(path.join(ROOT, "src", n), path.join(SCR, n));
  const kits = read(path.join(ROOT, "src", "include", "st_kits.inc"), path.join(SCR, "include", "st_kits.inc"));
  const build = src("st_build.sma"), load = src("st_loadout.sma");
  assert.match(kits, /#define ST_RES_SHIELD\s+14\b/);
  const names = (t) => t.match(/g_res_name\[[^\]]*\]\[\] = \{([\s\S]*?)\};/)[1].match(/"[^"]*"/g);
  assert.deepEqual(names(build), names(load));
  assert.equal(names(build)[14], '"Combat Shielding"');
  const row = (k) => build.match(new RegExp(`g_res_${k}\\[[^\\]]*\\] = \\{([^}]*)\\}`))[1].split(",").map(Number);
  assert.deepEqual([row("cost")[14], row("time")[14], row("need")[14]], [1500, 240, 11]);
  assert.equal(row("cost").reduce((a, b) => a + b), 11350, "the docs' total");
  assert.ok(load.indexOf('"st_shield_", 10') < load.indexOf('equal(name, "st_", 3)'), "the filter's shield branch comes before the catch-all");
});

test("the note's flags: nothing without a shield, and a seat or a Mech bars the switch", () => {
  assert.equal(R.St_ShieldFlags(false, true, true, true, true), 0);
  assert.equal(R.St_ShieldFlags(true, false, false, false, false), 1);
  assert.equal(R.St_ShieldFlags(true, true, false, false, false), 3);
  assert.equal(R.St_ShieldFlags(true, true, true, false, false), 7);
  assert.equal(R.St_ShieldFlags(true, false, false, true, false), 9);
  assert.equal(R.St_ShieldFlags(true, false, false, false, true), 9);
});
