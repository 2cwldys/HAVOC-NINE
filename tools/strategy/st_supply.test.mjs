// The supply system's rules (include\st_supply.inc, what st_supply.amxx is compiled from).
//
//   node --test tools/strategy/st_supply.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
// whole numbers only; a division cuts, as the game's does
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_supply.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#define (\w+)\s+(\d+)/gm, "const $1 = $2;").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (\w+)/gm, "function $1").replace(/\bnew /g, "let ").replace(/= ([^;\n]*\/[^;\n]*);/g, "= Math.trunc($1);");
const [made, move, claim] = new Function(js + "\nreturn [St_SupplyMade, St_SupplyMove, St_SupplyClaim];")();

test("the home base makes supplies by the minute, faster with zones", () => {
  assert.equal(made(60000, 12, 0, 10), 1200);
  assert.equal(made(1000, 12, 0, 10), 20);
  assert.equal(made(60000, 12, 3, 10), 1560);
  assert.equal(made(0, 12, 3, 10), 0);
  assert.equal(made(60000, 0, 3, 10), 0);
});

test("a move takes no more than there is, fits, and is asked for", () => {
  assert.equal(move(50, 0, 30, 100), 30);
  assert.equal(move(5, 0, 30, 100), 5);
  assert.equal(move(50, 28, 30, 100), 2);
  assert.equal(move(50, 0, 30, 4), 4);
  assert.equal(move(50, 31, 30, 4), 0);
});

test("the emptiest barracks is served first, the nearer of two equals", () => {
  assert.ok(claim(0, 0, 30, 5000) > claim(20, 0, 30, 5000));
  assert.ok(claim(10, 0, 30, 2000) > claim(10, 0, 30, 9000));
  assert.equal(claim(30, 0, 30, 0), -1);
  assert.equal(claim(10, 20, 30, 0), -1);
});
