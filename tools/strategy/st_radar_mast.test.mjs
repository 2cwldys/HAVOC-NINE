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
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^\s*#.*$/gm, "").replace(/^stock bool:(\w+)/gm, "function $1").replace(/Float:/g, "");
const inMast = new Function(js + "\nreturn St_InMast;")();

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
