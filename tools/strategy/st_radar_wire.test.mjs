// st_radar's packing (include\st_radar.inc): with two sides the bytes on the wire are those of the formulas it replaced.
//
//   node --test tools/strategy/st_radar_wire.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => fs.readFileSync(path.join(ROOT, ...p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src", "include", "st_radar.inc"), sma = read("src", "st_radar.sma");
const stock = (name) => {
  const m = inc.match(new RegExp("stock " + name + "\\(([^)]*)\\)\\s*\\{([\\s\\S]*?)\\n\\}"));
  return new Function(...m[1].split(",").map((a) => a.trim()), m[2].replace(/\bnew /g, "let "));
};
const [buildSide, pack, zoneByte, zoneProg, zoneDef] = ["St_BuildSide", "St_ZonePack", "St_ZoneByte", "St_ZoneProg", "St_ZoneDef"].map(stock);

test("a zone's three bytes are the old ones for every two-side state", () => {
  for (const owner of [0, 1, 2]) for (const taker of [0, 1, 2]) for (const base of [0, 1, 2])
    for (const prog of [0, 1, 50, 100, 255]) for (const def of [0, 1, 17, 255]) {
      const old = (owner | (taker << 2) | (base << 4) | (def > 0 ? 64 : 0)) | (prog << 8) | (def << 16);
      const s = pack(owner, taker, base, def > 0 ? 1 : 0, prog, def);
      assert.deepEqual([zoneByte(s), zoneProg(s), zoneDef(s)], [old & 255, (old >> 8) & 255, (old >> 16) & 255]);
    }
});

test("four sides' states stay apart as kept", () => {
  const seen = new Set();
  for (let owner = 0; owner <= 4; owner++) for (let taker = 0; taker <= 4; taker++) for (let base = 0; base <= 4; base++) seen.add(pack(owner, taker, base, 1, 255, 255));
  assert.equal(seen.size, 125);
});

test("a building's side reads as before for two sides, and as itself for 3 and 4", () => {
  for (const side of [0, 1, 2, 3, 4]) for (const flags of [0, 1, 3, 7]) for (const kind of [0, 1, 255]) {
    const bst = flags | (side << 8) | (kind << 16);
    assert.equal(buildSide(bst), side);
    if (side <= 2) assert.equal(buildSide(bst), (bst >> 8) & 3);
  }
});

test("no side is read through a two-bit mask, and the told bits are their own array", () => {
  assert.doesNotMatch(sma, /\((bst|s) >> 8\) & 3/);
  assert.doesNotMatch(sma, /29 \+ side/);
  assert.match(sma, /g_btold\[b\] = told;/);
  assert.doesNotMatch(sma, /3 - side/);
});

test("a hostile's unit byte carries the same side bit as before", () => {
  // the old code passed 3 - side for every hostile; now a soldier of a side passes its own, anything else the first enemy
  const bit = (s) => (s === 2 ? 8 : 0);
  for (const side of [1, 2]) for (const code of [3 - side, 5, 6]) {
    const now = code === 1 || code === 2 ? code : 3 - side;
    assert.equal(bit(now), bit(3 - side));
  }
  assert.match(sma, /St_IsSide\(code\) \? code : St_NextFoe\(side, 0\)/);
  // the neutrals' and mutants' codes (5 and 6) are never sent: the player byte and the kind are chosen as before
  assert.match(sma, /new kind = UNIT_FOE_AI, who = code == ST_HOS_NEUTRAL \? 255 : 0;\n\t\tif \(code == ST_HOS_MUTANT\)\n\t\t\{\n\t\t\tkind = UNIT_MUTANT;/);
  assert.doesNotMatch(sma, /w_(byte|short)\([^;]*g_hcode/);
});

test("version 2: a zone's bytes are the ones h9_strategy_calc.h takes apart", () => {
  const bits = stock("St_ZoneBits4"), base = stock("St_ZoneBase");
  for (let o = 0; o <= 4; o++) for (let t = 0; t <= 4; t++) for (let b = 0; b <= 4; b++) for (const d of [0, 1]) {
    const s = pack(o, t, b, d, 100, 255);
    assert.deepEqual([bits(s) & 7, (bits(s) >> 3) & 7, (bits(s) >> 6) & 1, base(s)], [o, t, d, b]);
  }
});

test("a node's byte: two sides as before, four sides owner | state << 3", () => {
  const byte = stock("St_NodeByte");
  for (let o = 0; o <= 4; o++) for (const st of [0, 1, 2]) {
    assert.equal(byte(o | (st << 3), true), o | (st << 3));
    if (o <= 2) assert.equal(byte(o | (st << 3), false), o | (st << 2));
  }
});

test("a building's byte: side | flags << 2, or << 3 with four sides", () => {
  const byte = stock("St_BuildByte");
  for (let side = 0; side <= 4; side++) for (let f = 0; f <= 15; f++) {
    assert.deepEqual([byte(side, f, true) & 7, byte(side, f, true) >> 3], [side, f]);
    if (side <= 2) assert.equal(byte(side, f, false), side | (f << 2));
  }
});

test("units: a message stays under the client's 192 bytes in both forms", () => {
  const n = (name) => Number(sma.match(new RegExp("#define " + name + " +(\\d+)"))[1]);
  assert.ok(7 + 5 * n("UNITS_PER_MSG") <= 192);
  assert.ok(7 + 6 * n("UNITS_PER_MSG4") <= 192);
  assert.doesNotMatch(sma, /== UNITS_PER_MSG\b/);
});
