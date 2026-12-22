// When the commander may force a respawn wave (include\st_forcewave.inc, what st_forcewave.amxx is compiled from).
//
//   node --test tools/strategy/st_forcewave.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
// the include keeps to whole numbers, "new" and plain ifs: stocks become functions
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_forcewave.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#define (\w+)\s+(\d+)/gm, "const $1 = $2;").replace(/^\s*#.*$/gm, "").replace(/^stock (\w+)/gm, "function $1").replace(/\bnew /g, "let ");
const why = new Function(js + "\nreturn St_ForceWaveWhy;")();

// enabled, in play, commander, barracks, cooldown left, waiting, st_forcewave_min, pool, price, reserve
const ok = [1, 1, 1, 1, 0, 3, 1, 1000, 500, 150];
const with_ = (i, v) => why(...ok.map((x, k) => (k === i ? v : x)));

test("it can be called when everything is there", () => {
  assert.equal(why(...ok), 0);
});

test("each thing that stops it, in order", () => {
  assert.equal(with_(0, 0), 1);
  assert.equal(with_(1, 0), 2);
  assert.equal(with_(2, 0), 3);
  assert.equal(with_(3, 0), 4);
  assert.equal(with_(4, 12), 5);
  assert.equal(with_(5, 0), 6);
});

test("nobody waiting refuses it even with st_forcewave_min 0", () => {
  assert.equal(why(1, 1, 1, 1, 0, 0, 0, 1000, 500, 150), 6);
  assert.equal(why(1, 1, 1, 1, 0, 3, 5, 1000, 500, 150), 6);
});

test("the pool stays at the respawn reserve or above; a free wave needs no credits", () => {
  assert.equal(with_(7, 650), 0);
  assert.equal(with_(7, 649), 7);
  assert.equal(why(1, 1, 1, 1, 0, 3, 1, 0, 0, 150), 0);
});
