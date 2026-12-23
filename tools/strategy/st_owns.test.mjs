// What a player carries: every TS gun is the game's one weapon item, so get_user_weapons cannot say which he has.
//
//   node --test tools/strategy/st_owns.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (f) => fs.readFileSync(path.join(ROOT, f), "latin1");

test("no Strategy plugin asks the game's weapon list which gun a player has", () => {
  for (const f of fs.readdirSync(path.join(ROOT, "src")).filter((n) => /^st_\w+\.sma$/.test(n)))
    assert.doesNotMatch(read("src/" + f), /get_user_weapons\s*\(/, f);
});

test("the launcher, the Barrett and the class tools are asked of st_loadout's record", () => {
  const av = read("src/st_antiveh.sma");
  assert.match(av, /return owns_gun\(id, TSW_M82A1\);/);
  assert.match(av, /return owns_gun\(id, AV_LAUNCHER\);/);
  assert.match(av, /g_have_ws && ts_weaponstate\(id, w, ws\)/);
  assert.match(read("src/st_loadout.sma"), /if \(!owns\(id, wpn\[i\]\) && wpn\[i\] != held\)/);
});
