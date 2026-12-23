// st_sides_play goes back to 2 as a map ends (mp.dll), so a map of a mode that does not load ts_strategy never keeps the 3 or 4
// of the map before. The order on a changelevel: the engine ends the map (ServerDeactivate), then loads the next one, whose
// plugins (ts_strategy's plugin_precache among them) speak after it.
//
//   node --test tools/strategy/st_sides_reset.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => fs.readFileSync(path.join(ROOT, ...p), "latin1").replace(/\r\n/g, "\n");
const body = (text, head) => text.slice(text.indexOf(head), text.indexOf("\n}", text.indexOf(head)));

test("the library sets two sides back as the map ends, and nowhere at a map's start", (t) => {
  if (!fs.existsSync(path.join(ROOT, "reTS"))) return t.skip("no reTS sources in this tree");
  const client = read("reTS", "dlls", "client.cpp");
  assert.match(body(client, "void ServerDeactivate()"), /CVAR_SET_FLOAT\("st_sides_play", 2\.0f\)/);
  assert.equal(client.match(/CVAR_SET_FLOAT\("st_sides_play"/g).length, 1);
});

test("ts_strategy sets its number in plugin_precache of each of its maps", () => {
  assert.match(body(read("src", "ts_strategy.sma"), "public plugin_precache()"), /sides_at_start\(\);/);
});
