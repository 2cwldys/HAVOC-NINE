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
  .replace(/^stock (?:(?:Float|bool):)?(\w+)/gm, "function $1").replace(/Float:/g, "").replace(/\bnew /g, "let ");
const [turn, off, ready] = new Function(js + "\nreturn [St_TowerTurn, St_TowerOff, St_TowerReady];")();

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
