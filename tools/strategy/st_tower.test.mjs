// The MG Tower's aiming rules (include\st_tower.inc, what st_build.amxx is compiled from).
//
//   node --test tools/strategy/st_tower.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_tower.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#define (\w+)\s+([\d.]+)/gm, "const $1 = $2;").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (?:(?:Float|bool):)?(\w+)/gm, "function $1").replace(/Float:/g, "").replace(/^function .*$/gm, (l) => l.replace(/\bconst |\[\d*\]/g, "")).replace(/\bnew /g, "let ").replace(/case ([\d, ]+):/g, (_, l) => l.split(",").map((n) => `case ${n.trim()}:`).join(" "));
const [turn, off, ready, atRank, atLay] = new Function("const floatsqroot = Math.sqrt;\n" + js + "\nreturn [St_TowerTurn, St_TowerOff, St_TowerReady, St_AtRank, St_AtLay];")();

test("the head turns no faster than its step, the short way round", () => {
  assert.equal(turn(10, 100, 15), 25);
  assert.equal(turn(10, 14, 15), 14);
  assert.equal(turn(350, 20, 15), 5);
  assert.equal(turn(5, 340, 15), 350);
});

test("how far two angles are apart", () => {
  assert.equal(off(350, 10), 20);
  assert.equal(off(10, 350), 20);
  assert.equal(off(0, 180), 180);
});

test("it fires only after the aim time and on the target", () => {
  assert.equal(ready(0.4, 0.5, 0, 0), false);
  assert.equal(ready(0.5, 0.5, 0, 0), true);
  assert.equal(ready(2, 0.5, 5, 0), false);
  assert.equal(ready(2, 0.5, 0, 5), false);
});

test("the Anti-Tank Gun: armour first, then what is soft, never what flies", () => {
  // st_vehicle_info's types (st_api.inc ST_VEH_*): the numbers are the ones in the file
  const api = fs.readFileSync(path.join(ROOT, "src", "include", "st_api.inc"), "latin1"), t = (n) => Number(api.match(new RegExp(`#define ST_VEH_${n}\\s+(\\d+)`))[1]);
  for (const n of ["TANK", "APC", "ARTY", "WALKER"]) assert.equal(atRank(t(n)), 2, n);
  for (const n of ["BUGGY", "TRUCK", "SUPPLY"]) assert.equal(atRank(t(n)), 1, n);
  for (const n of ["HELI"]) assert.equal(atRank(t(n)), 0, n);
  assert.equal(atRank(0), 0);
});

test("the Anti-Tank Gun is laid so that its shell meets what moves", () => {
  const speed = 4500, fall = 200;
  for (const [at, vel] of [[[2500, 0, 50], [0, 0, 0]], [[2500, 800, 50], [0, 400, 0]], [[-900, 2700, -300], [300, -250, 0]]]) {
    const aim = [0, 0, 0];
    atLay([0, 0, 46], at, vel, speed, fall, aim);
    const d = aim.map((v, k) => v - [0, 0, 46][k]), len = Math.hypot(...d), u = d.map((v) => v / len);
    let best = 1e9;
    for (let s = 0; s < 1.5; s += 0.001) {
      const p = [u[0] * speed * s, u[1] * speed * s, 46 + u[2] * speed * s - 0.5 * fall * s * s], q = at.map((v, k) => v + vel[k] * s);
      best = Math.min(best, Math.hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]));
    }
    assert.ok(best < 12, `misses by ${best.toFixed(1)}`);
  }
});
