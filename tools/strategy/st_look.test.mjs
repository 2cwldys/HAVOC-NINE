// How a side looks on the join team cards (include\st_look.inc, st_radar.sma).
//
//   node --test tools/strategy/st_look.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => fs.readFileSync(path.join(ROOT, ...p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src", "include", "st_look.inc"), sma = read("src", "st_radar.sma");
const js = inc.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, n, a) => `function ${n}(${a.replace(/const |\[\]/g, "")})`)
  .replace(/\bnew /g, "let ").replace(/'(.)'/g, (m, ch) => String(ch.charCodeAt(0)));
const [plain, reads, reads2] = new Function(js + "\nreturn [St_PlainName, St_ReadsLook, St_ReadsV2];")();
const cells = (s) => [...Buffer.from(s, "latin1"), 0];

test("a file's name is plain: no path, no dots, not too long", () => {
  for (const ok of ["hel", "hel_assault", "A-1"]) assert.equal(plain(cells(ok), 31), true, ok);
  for (const no of ["", "..", "a/b", "a\\b", "x.tga", "a b", "x".repeat(24)]) assert.equal(plain(cells(no), 23), false, no);
});

test("LOOK goes to a game that says 123 or more, never to 1 or 12", () => {
  for (const [s, yes] of [["1", false], ["12", false], ["123", true], ["124", true], ["", false]]) assert.equal(reads([...cells(s), 0, 0]), yes, s);
});

test("version 2 of the feed goes only to a game that says 124 or more", () => {
  for (const [s, yes] of [["1", false], ["12", false], ["123", false], ["124", true], ["", false]]) assert.equal(reads2([...cells(s), 0, 0]), yes, s);
  assert.match(sma, /return info\[0\] == '1' && \(!g_v4 \|\| St_ReadsV2\(info\)\);/);
  assert.match(sma, /\(flags && g_v4\) \? FEED_VERSION4 : FEED_VERSION/);
});

test("the message is as h9_strategy_calc.h reads it, after HELLO and NAMES", () => {
  assert.match(sma, /names\(id\);\n\tlooks\(id\);/);
  assert.match(sma, /w_begin\(OP_LOOK\);\n\t\tw_byte\(side\);\n\t\tw_byte\(sides\);\n\t\tw_byte\(flags\);\n\t\tw_byte\(rgb\[0\]\);/);
  assert.match(sma, /#define OP_LOOK +15/);
});
