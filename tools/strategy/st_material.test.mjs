// Every texture of the Strategy set (h9rustwater.wad) has its material by its name (reTS/common/h9_stmaterial.h), and both libraries ask for it.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1");
const words = [...read("reTS/common/h9_stmaterial.h").matchAll(/\{"(\w+)", '(\w)'\}/g)].map((m) => [m[1], m[2]]);
const of = (name) => words.find(([w]) => name.replace(/^[!{]/, "").slice(3).toLowerCase().includes(w))?.[1];

test("no texture of the set is left out", () => {
  const wad = fs.readFileSync(path.join(ROOT, "H9XASH/ts/h9rustwater.wad"));
  const n = wad.readInt32LE(4), at = wad.readInt32LE(8), names = [];
  for (let i = 0; i < n; i++) names.push(wad.toString("latin1", at + 32 * i + 16, at + 32 * i + 32).split("\0")[0]);
  assert.ok(names.length > 30);
  assert.deepEqual(names.filter((x) => !of(x)), []);
  assert.equal(of("st_dustgrav"), "D");
  assert.equal(of("st_iron"), "M");
});

test("both libraries fall back on it, after materials.txt", () => {
  for (const f of ["reTS/pm_shared/pm_shared.cpp", "reTS/dlls/sound.cpp"]) assert.match(read(f), /H9St_Material\(name\)[^\n]*\r?\n\s*return own != 0 \? own : CHAR_TEX_CONCRETE;/);
});

test("the sounds are there, and no more than the client asks for", () => {
  const table = [...read("reTS/cl_dll/h9_stimpact_calc.h").matchAll(/\{"(\w+)", (\d), [\d.]+f, \d+\}/g)].map((m) => [m[1], +m[2]]);
  assert.equal(table.length, 4);
  const want = [...table, ["snap", 3]].flatMap(([s, k]) => Array.from({ length: k }, (_, i) => `${s}${i + 1}.wav`)).sort();
  for (const d of ["H9XASH", "xash3d-h9-patches/overlay"]) assert.deepEqual(fs.readdirSync(path.join(ROOT, d, "ts/sound/h9/imp")).sort(), want);
});
