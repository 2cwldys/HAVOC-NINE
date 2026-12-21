// STRATEGY: the Assault class is never capped, in the rules (st_loadout's class_limit, the config lists, the match mode's tiers) and
// in what the class list shows. Source checks, no game.   node --test tools/strategy/st_assault_unlimited.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const rd = (...p) => fs.readFileSync(path.join(ROOT, ...p), "latin1").replace(/\r\n/g, "\n");
const SMA = ["src/st_loadout.sma", "AMXMODX/plugins/st_loadout.sma", "H9XASH/ts/addons/amxmodx/scripting/st_loadout.sma"];

for (const f of SMA) {
  test(`${f}: class_limit answers 0 for the Assault first, and the class list says so`, () => {
    const s = rd(...f.split("/"));
    assert.match(s, /class_limit\(cls\)\n\{\n\tif \(cls == 1\)\n\t\{\n\t\treturn 0;\n\t\}/);
    assert.match(s, /c == 1 \? \(c == playing \? "yours, no limit" : "no limit"\)/);
  });
}

test("the mirrored st_loadout.sma copies are the same", () => {
  const [a, ...rest] = SMA.map((f) => rd(...f.split("/")));
  for (const b of rest) assert.equal(b, a);
});

for (const f of ["H9XASH/ts/addons/amxmodx/configs/ts_strategy.cfg", "H9XASH/presets/ts_strategy.Strategy.cfg"]) {
  test(`${f}: st_class_limits leaves the Assault at 0`, () => {
    const m = rd(...f.split("/")).match(/^st_class_limits\s+"([^"]*)"/m);
    assert.ok(m);
    assert.equal(Number(m[1].split(",")[0]), 0);
  });
}

test("the match mode's tsm_class_limits leaves the Assault at 0", () => {
  for (const f of ["H9XASH/ts/addons/amxmodx/configs/ts_matchmode.cfg", "H9XASH/presets/ts_matchmode.Strategy.cfg"]) {
    const m = rd(...f.split("/")).match(/^tsm_class_limits\s+"([^"]*)"/m);
    assert.ok(m, f);
    assert.equal(Number(m[1].split(",")[0]), 0, f);
  }
});

test("the player tiers add only to a cap above 0 (so 0 stays 0 at every tier)", () => {
  const s = rd("src", "ts_matchmode.sma");
  assert.match(s, /if \(g_class_limit\[ci\] > 0 && add\)/);
  // a claimed mode's rule of 0 is never raised: class_limit_of gives 0 for it
  assert.match(s, /return \(g_mode_class_limit\[cls - 1\] > 0\) \? g_mode_class_limit\[cls - 1\] : 0;/);
});
