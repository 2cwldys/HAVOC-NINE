// The manned MG tower's gun, as st_build.sma shoots from it, against the model's own numbers (mgtower\new\rig.json).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const root = new URL("../../", import.meta.url);
const sma = fs.readFileSync(new URL("src/st_build.sma", root), "latin1");
const rig = JSON.parse(fs.readFileSync(new URL("export-weapons/strategy/buildings/mgtower/new/rig.json", root), "utf8"));
const num = (name) => Number(sma.match(new RegExp(`#define ${name}\\s+([0-9.]+)`))[1]);

test("the muzzle and pivot are the model's", () => {
  const gun = rig.crew_points.guns[0];
  assert.deepEqual([num("SB_TW_PIVOT_T"), 0, num("SB_TW_PIVOTZ_T")], gun.pivot);
  assert.deepEqual([num("SB_TW_PIVOT_T") + num("SB_TW_BORE_T"), 0, num("SB_TW_PIVOTZ_T") + num("SB_TW_OVER_T")], gun.muzzle);
  assert.equal(num("SB_TW_EYE_T"), gun.bore);
});
