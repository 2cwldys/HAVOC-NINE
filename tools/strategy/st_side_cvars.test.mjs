// Sides 3 and 4 can be set wherever sides 1 and 2 can: each family of side cvars is registered for all four, with placeholders.
//
//   node --test tools/strategy/st_side_cvars.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (f) => fs.readFileSync(path.join(ROOT, "src", f), "latin1");
const host = read("ts_strategy.sma");
const mech = read("st_mech.sma");

test("names, tags, soldier models and colours of sides 3 and 4", () => {
  for (const n of [3, 4])
    for (const name of [`tsm_team${n}_name`, `tsm_team${n}_name_h9`, `tsm_team${n}_tag_h9`, `st_side${n}_model`, `st_side${n}_color`])
      assert.ok(host.includes(`register_cvar("${name}",`), name);
});

test("Mech walker and pilot of every side", () => {
  for (const n of [1, 2, 3, 4])
    for (const name of [`st_mech_model${n}`, `st_mech_pilot${n}`]) assert.ok(mech.includes(`register_cvar("${name}",`), name);
});

test("vehicle models of every side", () =>
  assert.match(read("st_vmod.sma"), /g_suffix\[ST_SIDES_MAX \+ 1\]\[\] = \{ "", "1", "2", "3", "4" \}/));
