// The safe walk over the entities near a point outside Strategy (include\\h9_sphere.inc): it is Strategy's walk under another name, whose
// rules st_sphere.test.mjs runs against a mocked engine; and no plugin we ship loops on the engine's search without a bound.
//
//   node --test tools/strategy/h9_sphere.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const DIRS = ["src", "AMXMODX/plugins", "H9XASH/ts/addons/amxmodx/scripting", "ts/addons/amxmodx/scripting", "H9ApolloRP/base/addons/amxmodx/scripting"]
  .map((d) => path.join(ROOT, d)).filter((d) => fs.existsSync(d));
const read = (p) => fs.readFileSync(p, "latin1").replace(/\r\n/g, "\n");

test("every copy of h9_sphere.inc is Strategy's walk, name for name", () => {
  const code = (s) => s.slice(s.indexOf("#if defined"));
  const want = code(read(path.join(ROOT, "src", "include", "st_sphere.inc"))).replaceAll("st_sphere", "h9_sphere");
  const copies = DIRS.map((d) => path.join(d, "include", "h9_sphere.inc"));
  for (const p of copies) assert.equal(code(read(p)), want, p);
});

// a loop that feeds the engine's answer back in, other than one with a bound of its own rounds
function bare(text) {
  const bad = [];
  text.split("\n").forEach((l, i, all) => {
    if (/^\s*(\/\/|\*)/.test(l)) return;
    const m = l.match(/(\w+)\s*=\s*(?:engfunc\s*\(\s*EngFunc_FindEntityInSphere\s*,|(?:fm_)?find_ent_in_sphere\s*\(|EF_FindEntityInSphere\s*\()\s*(\w+)/);
    if (!m || m[1] !== m[2]) return;
    if (all.slice(Math.max(0, i - 3), i).some((x) => /for \(new guard = 0; guard < \d+; guard\+\+\)/.test(x))) return;
    bad.push(`${i + 1}: ${l.trim()}`);
  });
  return bad;
}

test("the check itself sees the old loops and lets a bounded one pass", () => {
  assert.equal(bare("\twhile ((ent = engfunc(EngFunc_FindEntityInSphere, ent, muzzle, 9.0)) > 0)").length, 1);
  assert.equal(bare("\twhile((e = find_ent_in_sphere(e,at,64.0)) != 0)").length, 1);
  assert.equal(bare("\tfor (new guard = 0; guard < 96; guard++)\n\t{\n\t\tent = engfunc(EngFunc_FindEntityInSphere, ent, org, 96.0);").length, 0);
});

test("no shipped plugin loops on the engine's own search", () => {
  const bad = [];
  for (const d of DIRS) for (const f of fs.readdirSync(d)) if (f.endsWith(".sma")) for (const b of bare(read(path.join(d, f)))) bad.push(`${path.join(d, f)}:${b}`);
  assert.deepEqual(bad, []);
});
