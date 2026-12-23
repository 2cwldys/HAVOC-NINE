// STRATEGY's anti-vehicle weapons without a game: include\st_antiveh.inc itself, turned into JavaScript and run.
//
//   node --test tools/strategy/st_antiveh.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
let t = fs.readFileSync(path.join(ROOT, "src", "include", "st_antiveh.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$|^#define _\w+_included\s*$/gm, "")
  .replace(/^#define (\w+)\s+(-?\d+).*$/gm, "const $1 = $2;")
  .replace(/^stock (?:\w+:)?(\w+)\(([^)]*)\)/gm, (m, name, args) => `function ${name}(${args.replace(/\w+:/g, "")})`);
const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
const R = new Function(`${t}\nreturn {${names.join(", ")}};`)();

test("taking one at the Armory", () => {
  const why = (what, over = {}) => {
    const a = { on: true, alive: true, at: true, have: 0, most: 2, pool: 1000, cost: 150, reserve: 200, ...over };
    return R.St_AvTakeWhy(what, a.on, a.alive, a.at, a.have, a.most, a.pool, a.cost, a.reserve);
  };
  assert.equal(why(R.ST_AV_SATCHEL), R.ST_AV_OK);
  assert.equal(why(R.ST_AV_SATCHEL, { on: false }), R.ST_AV_OFF);
  assert.equal(why(R.ST_AV_SATCHEL, { alive: false }), R.ST_AV_DEAD);
  assert.equal(why(R.ST_AV_SATCHEL, { at: false }), R.ST_AV_AWAY);
  assert.equal(why(R.ST_AV_SATCHEL, { have: 2 }), R.ST_AV_FULL);
  assert.equal(why(R.ST_AV_ROCKET, { have: 1, most: 1 }), R.ST_AV_HEAVY);
  assert.equal(why(R.ST_AV_SATCHEL, { pool: 349 }), R.ST_AV_CREDITS);
  assert.equal(why(R.ST_AV_SATCHEL, { pool: 350 }), R.ST_AV_OK, "the respawn reserve stays");
});

test("the satchel's fuse, beep and blast", () => {
  assert.equal(R.St_SatchelArmed(10, 10.5), false);
  assert.equal(R.St_SatchelArmed(10, 11), true);
  assert.equal(R.St_SatchelBeep(8), 1);
  assert.equal(R.St_SatchelBeep(2), 0.25);
  assert.equal(R.St_SatchelHurt(0, 200, 200), 200);
  assert.equal(R.St_SatchelHurt(100, 200, 200), 100);
  assert.equal(R.St_SatchelHurt(200, 200, 200), 0);
});

test("the class kit: an Engineer's satchel once a life, without duplicates", () => {
  assert.equal(R.St_AvKitGive(true, 1, 0, 2), 1);
  assert.equal(R.St_AvKitGive(false, 1, 0, 2), 0);
  assert.equal(R.St_AvKitGive(true, 0, 0, 2), 0, "given already");
  assert.equal(R.St_AvKitGive(true, 1, 2, 2), 0, "no more than he may carry");
  assert.equal(R.St_AvKitGive(true, 2, 1, 2), 1);
  assert.equal(R.St_AvKitBack(false, 1, 2), 1, "another class gives the kit's one back, keeps the bought one");
  assert.equal(R.St_AvKitBack(false, 1, 0), 0, "a used one is not asked back");
  assert.equal(R.St_AvKitBack(true, 1, 1), 0);
});

test("the class kit: a Heavy's launcher, light or four-rocket, never both", () => {
  assert.equal(R.St_AvKitLauncher(true, 1, true, false, false), 1);
  assert.equal(R.St_AvKitLauncher(true, 1, true, false, true), 2);
  assert.equal(R.St_AvKitLauncher(true, 1, true, true, false), 0, "once a life");
  assert.equal(R.St_AvKitLauncher(true, 1, false, false, false), 0);
  assert.equal(R.St_AvKitLauncher(true, 0, true, false, false), 0);
  assert.equal(R.St_AvKitLauncher(false, 1, true, false, false), 0, "no light launcher on the server: no kit item");
});
