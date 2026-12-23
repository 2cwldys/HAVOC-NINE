// A ground vehicle's smoke and the guns that aim by themselves (include\st_smoke.inc, in st_build.amxx and st_sentry.amxx).
//
//   node --test tools/strategy/st_smoke.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src/include/st_smoke.inc"), ROUND = Number(/#define ST_SMOKE_ROUND\s+([\d.]+)/.exec(inc)[1]);
const code = /stock bool:St_SmokeBetween\([^)]*\)\n\{([\s\S]*?)\n\}/.exec(inc)[1].replace(/Float:/g, "").replace(/\bnew /g, "let ").replace(/(\w)\[3\]/g, "$1 = [0, 0, 0]");
const between = new Function("a", "b", "c", "round", "floatclamp", code);
const hides = (a, b, c) => between(a, b, c, ROUND, (v, lo, hi) => Math.min(Math.max(v, lo), hi));

test("in the cloud and behind it: hidden", () => {
  assert.equal(ROUND, 210);
  assert.equal(hides([0, 0, 90], [1000, 0, 50], [1000, 0, 50]), true, "the vehicle itself");
  assert.equal(hides([0, 0, 90], [1000, 150, 30], [1000, 0, 50]), true, "a man beside it");
  assert.equal(hides([0, 0, 90], [1400, 60, 30], [800, 0, 50]), true, "a man behind it");
  assert.equal(hides([0, 0, 90], [900, 0, 30], [100, 100, 50]), true, "the gun stands in it");
});

test("beside it, before it and past the gun: in sight", () => {
  assert.equal(hides([0, 0, 90], [1000, 400, 30], [1000, 0, 50]), false);
  assert.equal(hides([0, 0, 90], [500, 0, 30], [1000, 0, 50]), false, "before the cloud");
  assert.equal(hides([0, 0, 90], [500, 0, 30], [-400, 0, 50]), false, "the cloud is behind the gun");
});

test("the towers and the sentry ask it when they choose, a player at the gun does not", () => {
  const build = read("src/st_build.sma"), sentry = read("src/st_sentry.sma");
  const fn = (text, name) => new RegExp(`\\n(?:bool:)?${name}\\([^\\n]*\\)\\n\\{[\\s\\S]*?\\n\\}`).exec(text)[0];
  for (const f of ["tower_may_shoot", "tower_target_at"]) assert.match(fn(build, f), /St_SmokeHides/, f);
  assert.doesNotMatch(fn(build, "tower_manned"), /Smoke/);
  assert.match(fn(sentry, "can_shoot"), /St_SmokeHides/);
});
