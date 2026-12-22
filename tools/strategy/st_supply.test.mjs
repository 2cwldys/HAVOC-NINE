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
  .replace(/^stock (\w+)/gm, "function $1").replace(/\bnew /g, "let ").replace(/bool:/g, "").replace(/return ([^;\n]*\/[^;\n]*);/g, "return Math.trunc($1);").replace(/= ([^;\n]*\/[^;\n]*);/g, "= Math.trunc($1);");
const [made, move, claim, load, score, homeCap, fromDepot, drop, crates, share, bits, body] = new Function(js + "\nreturn [St_SupplyMade, St_SupplyMove, St_SupplyClaim, St_SupplyLoad, St_SupplyScore, St_SupplyHomeCap, St_SupplyFromDepot, St_SupplyDrop, St_SupplyCrateCount, St_SupplyCrateShare, St_SupplyBits, St_SupplyCrateBody];")();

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

test("the truck shows its load in three steps", () => {
  assert.deepEqual([0, 1, 20, 21, 40, 41, 60].map((n) => load(n, 60)), [0, 1, 1, 2, 2, 3, 3]);
});

test("use raises a claim, danger lowers it, a dangerous or full place gets no truck", () => {
  assert.equal(score(50, 10, 0), 60);
  assert.equal(score(50, 90, 0), 80);
  assert.equal(score(50, 0, 40), 30);
  assert.equal(score(50, 0, 100), -1);
  assert.equal(score(-1, 20, 0), -1);
});

test("a home depot raises the home cap; a draw takes from the depot first", () => {
  assert.equal(homeCap(200, 0, 200), 200);
  assert.equal(homeCap(200, 2, 200), 600);
  assert.equal(fromDepot(20, 120), 20);
  assert.equal(fromDepot(20, 8), 8, "the rest comes out of the building's own");
  assert.equal(fromDepot(1, 0), 0);
});

test("a destroyed truck leaves half its load, a crate a ten, at most three", () => {
  assert.equal(drop(60, 50), 30);
  assert.equal(drop(5, 50), 2);
  assert.equal(drop(0, 50), 0);
  assert.equal(drop(60, 0), 0);
  assert.equal(crates(30), 3);
  assert.equal(crates(2), 1);
  assert.equal(crates(11), 2);
  assert.equal(crates(100), 3);
  assert.equal(crates(0), 0);
  for (const amount of [1, 17, 30, 100]) {
    const n = crates(amount);
    let sum = 0;
    for (let i = 0; i < n; i++) sum += share(amount, n, i);
    assert.equal(sum, amount);
  }
});

test("a crate is drawn by what it holds", () => {
  assert.deepEqual([1, 5, 6, 10, 11, 100].map(body), [0, 0, 1, 1, 2, 2]);
});

test("a place's bits: depot, low at a fifth, empty, makes none", () => {
  assert.equal(bits(false, 6, 30, false), 2);
  assert.equal(bits(false, 7, 30, false), 0);
  assert.equal(bits(true, 0, 200, false), 5);
  assert.equal(bits(true, 0, 200, true), 13);
});
