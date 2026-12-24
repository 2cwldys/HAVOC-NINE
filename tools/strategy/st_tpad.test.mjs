// STRATEGY's teleporter kit without a game: include\st_tpad.inc itself, turned into JavaScript and run.
//
//   node --test tools/strategy/st_tpad.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const t = fs.readFileSync(path.join(ROOT, "src", "include", "st_tpad.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$|^#define _\w+_included\s*$/gm, "")
  .replace(/^#define (\w+)\s+(-?\d+).*$/gm, "const $1 = $2;")
  .replace(/^stock (?:\w+:)?(\w+)\(([^)]*)\)/gm, (m, name, args) => `function ${name}(${args.replace(/\w+:/g, "")})`);
const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
const R = new Function(`${t}\nreturn {${names.join(", ")}};`)();

test("two a player, whatever the server asks for", () => {
  assert.equal(R.St_TpMost(2), 2);
  assert.equal(R.St_TpMost(1), 1);
  assert.equal(R.St_TpMost(9), 2, "the pads link two by two");
  assert.equal(R.St_TpMost(-1), 0);
});

test("carried and standing count together, a destroyed one frees its place", () => {
  assert.equal(R.St_TpRoom(0, 0, 2), 2);
  assert.equal(R.St_TpRoom(1, 1, 2), 0);
  assert.equal(R.St_TpRoom(0, 2, 2), 0);
  assert.equal(R.St_TpRoom(0, 1, 2), 1, "one of the two was destroyed");
  assert.equal(R.St_TpRoom(2, 1, 1), 0, "never below none");
});

test("a Combat Engineer's are given, nobody else's", () => {
  assert.equal(R.St_TpGive(true, 0, 0, 2), 2);
  assert.equal(R.St_TpGive(true, 1, 0, 2), 1);
  assert.equal(R.St_TpGive(true, 0, 2, 2), 0);
  assert.equal(R.St_TpGive(false, 0, 0, 2), 0);
});

test("another class gives the free ones back and keeps what it took at an Armory", () => {
  assert.equal(R.St_TpBack(false, 2, 2), 2);
  assert.equal(R.St_TpBack(false, 1, 2), 1);
  assert.equal(R.St_TpBack(false, 2, 1), 1);
  assert.equal(R.St_TpBack(true, 2, 2), 0);
});
