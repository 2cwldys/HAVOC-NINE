// The Radar Mast's ring (include\st_radar.inc, what st_radar.amxx is compiled from).
//
//   node --test tools/strategy/st_radar_mast.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_radar.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^\s*#.*$/gm, "").replace(/^stock (?:bool:)?(\w+)/gm, "function $1").replace(/\bnew /g, "let ").replace(/Float:/g, "");
const [inMast, foe, takes, share] = new Function("const ST_HOS_NEUTRAL = 5, ST_HOS_MUTANT = 6, float = Number, floatround = Math.ceil, floatround_ceil = 0;\n" + js
  + "\nreturn [St_InMast, St_Hostile, St_MastTakes, St_SpotShare];")();

test("inside the ring across the ground, the edge included", () => {
  assert.equal(inMast(0, 0, 6000), true);
  assert.equal(inMast(3600, 4800, 6000), true);
  assert.equal(inMast(3600, 4801, 6000), false);
  assert.equal(inMast(-6000, 0, 6000), true);
});

test("a radius of nothing covers nothing", () => {
  assert.equal(inMast(0, 0, 0), false);
  assert.equal(inMast(0, 0, -5), false);
});

test("a soldier of the other side, a neutral one and a mutant are foes; one's own and nothing are not", () => {
  assert.equal(foe(1, 2), true);
  assert.equal(foe(2, 2), false);
  assert.equal(foe(5, 1), true);
  assert.equal(foe(5, 2), true);
  assert.equal(foe(6, 1), true);
  assert.equal(foe(0, 1), false);
});

test("the mast takes mutants and soldiers each by its own switch", () => {
  assert.equal(takes(6, 1, 0), true);
  assert.equal(takes(6, 0, 1), false);
  assert.equal(takes(2, 0, 1), true);
  assert.equal(takes(5, 1, 0), false);
  assert.equal(takes(0, 1, 1), false);
});

test("a turn of the spotting takes its share of them and never more than the most", () => {
  assert.equal(share(0, 1, 16), 0);
  assert.equal(share(3, 1, 16), 1);
  assert.equal(share(128, 1, 16), 13);
  assert.equal(share(256, 1, 16), 16);
  assert.equal(share(100, 2, 16), 5);
});
