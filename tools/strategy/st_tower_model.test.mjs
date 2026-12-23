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

// The Anti-Tank Gun's, in both places that shoot from it: st_build.sma's SB_AT_* and mp.dll's TowerGun (reTS/dlls/h9_vehicle_calc.h).
const at = new URL("export-weapons/strategy/buildings/atgun/rig.json", root);
test("the Anti-Tank Gun's pin and muzzle are the model's", { skip: !fs.existsSync(at) && "its model is not in the tree yet" }, () => {
  const r = JSON.parse(fs.readFileSync(at, "utf8")), gun = r.crew_points.guns[0], bone = (n) => r.bones.find((b) => b.name === n).at;
  assert.deepEqual([num("SB_AT_PIN"), 0, num("SB_AT_PINZ")], bone("gun"));
  assert.deepEqual([num("SB_AT_PIN") + num("SB_AT_BORE"), 0, num("SB_AT_PINZ") + num("SB_AT_OVER")], gun.muzzle);
  const calc = fs.readFileSync(new URL("reTS/dlls/h9_vehicle_calc.h", root), "latin1");
  const row = calc.match(/\{TOWER_AT, "st_atgun", "[^"]*", \{[^}]*\}, \{([^}]*)\}, false, (-?\d+), (\d+)/);
  assert.deepEqual(row[1].split(",").map(Number), [num("SB_AT_PIN"), num("SB_AT_PINZ")]);
  assert.deepEqual([-Number(row[2]), Number(row[3])], [num("SB_AT_LOW"), num("SB_AT_HIGH")]);
});
