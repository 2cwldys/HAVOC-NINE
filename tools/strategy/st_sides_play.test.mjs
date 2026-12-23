// st_sides and st_sides_play (include\st_side.inc, ts_strategy.sma).
//
//   node --test tools/strategy/st_sides_play.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => fs.readFileSync(path.join(ROOT, ...p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src", "include", "st_side.inc"), sma = read("src", "ts_strategy.sma");
const body = (name) => {
  const m = inc.match(new RegExp("stock " + name + "\\(([^)]*)\\)\\s*\\{([\\s\\S]*?)\\n\\}"));
  return `function ${name}(${m[1]}) {${m[2].replace(/\bnew /g, "let ")}}`;
};
const [asked, inOrder, play] = new Function("ST_SIDES_MAX", ["St_SidesAsked", "St_BasesInOrder", "St_SidesPlay"].map(body).join("\n")
  + "\nreturn [St_SidesAsked, St_BasesInOrder, St_SidesPlay];")(4);
const mask = (...sides) => sides.reduce((m, s) => m | (1 << s), 0);

test("st_sides is brought into 2 to 4", () => assert.deepEqual([-1, 0, 1, 2, 3, 4, 5, 99].map(asked), [2, 2, 2, 2, 3, 4, 4, 4]));

test("bases count in order only", () => {
  assert.equal(inOrder(mask()), 0);
  assert.equal(inOrder(mask(1, 2)), 2);
  assert.equal(inOrder(mask(1, 2, 4)), 2);
  assert.equal(inOrder(mask(1, 2, 3, 4)), 4);
});

test("the sides in play are the smaller of the two, never under two", () => {
  assert.equal(play(4, mask(1, 2)), 2);
  assert.equal(play(4, mask(1, 2, 3)), 3);
  assert.equal(play(2, mask(1, 2, 3, 4)), 2);
  assert.equal(play(3, mask(1, 2, 3, 4)), 3);
  assert.equal(play(4, mask()), 2);
});

test("zones and nodes of a side that does not play are out, for two, three and four", () => {
  const keepIn = new Function(body("St_KeepInPlay").replace(/const |\[\](?=[,)])/g, "") + "\nreturn St_KeepInPlay;")();
  // nobody's, side 1, 2, 3, 4, nobody's
  const side = [undefined, 0, 1, 2, 3, 4, 0];
  const stay = (play) => { const keep = []; const n = keepIn(6, side, play, keep); return keep.slice(1, n + 1); };
  assert.deepEqual(stay(2), [1, 2, 3, 6]);
  assert.deepEqual(stay(3), [1, 2, 3, 4, 6]);
  assert.deepEqual(stay(4), [1, 2, 3, 4, 5, 6]);
  assert.match(sma, /set_sides_play\(\);\n\tnew gone = drop_absent\(\);/);
});

test("a map's mapconfig goes before ts_strategy.cfg, and that before the cvar as it stands", () => {
  const set = new Function(body("St_SidesSet") + "\nreturn St_SidesSet;")();
  assert.equal(set(3, 2, 4), 3);
  assert.equal(set(-1, 2, 4), 2);
  assert.equal(set(-1, -1, 4), 4);
  assert.match(sma, /set_pcvar_num\(g_cv_sides_play, 2\);|sides_at_start\(\);/);
  assert.match(sma, /new asked = g_sides_asked/);
});

test("the cvars are made in plugin_precache, three and four play where the map has the bases, and an admin is told when it has not", () => {
  const pre = sma.match(/public plugin_precache\(\)\n\{([\s\S]*?)\n\}/)[1];
  assert.match(pre, /register_cvar\("st_sides", "2"\)/);
  assert.match(pre, /register_cvar\("st_sides_play", "2"\)/);
  assert.match(sma, /play = min\(play, St_Sides\(\)\);/);
  assert.match(sma, /has bases for %d sides only: this match has %d\./);
  assert.match(sma, /tell_short\(id\);/);
  assert.match(sma, /no Strategy match on this map/);
});
