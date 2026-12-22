// The vehicle profiles (st_vprofile.inc) are read from the type table mp.dll runs on (reTS\dlls\h9_vehicle_calc.h): this fails when
// the table changed and the include was not written again (node tools/strategy/gen_vprofile.mjs).
import { test } from "node:test";
import assert from "node:assert/strict";
import { check, compiled, profileOf, table, TYPES } from "./gen_vprofile.mjs";

const TABLE = table();

test("st_vprofile.inc and its copies are what the type table gives now", () => {
  assert.deepEqual(check(), [], "run: node tools/strategy/gen_vprofile.mjs");
});

test("of a part with #else only what is compiled is read", () => {
  const t = (v) => `#define H9_X ${v}\na\n#if H9_X\nb\n#else\nc\n#endif\nd`;
  assert.equal(compiled(t(1)), "#define H9_X 1\na\nb\nd");
  assert.equal(compiled(t(0)), "#define H9_X 0\na\nc\nd");
  assert.throws(() => compiled("#if H9_NONE\n#endif"), /H9_NONE/);
});

test("the profiles read what the stock models are (seats, controllers, muzzles)", () => {
  const P = Object.fromEntries(TYPES.map(([k, fn]) => [k, profileOf(TABLE, fn)]));
  assert.deepEqual(TYPES.map(([k]) => k), ["tank", "apc", "truck", "buggy", "arty", "heli"], "st_vehicles' type order 1 to 6");
  assert.equal(P.tank.nSeats, 3);
  assert.equal(P.apc.nSeats, 8);
  assert.equal(P.heli.nSeats, 6);
  assert.equal(P.tank.ctl, 2, "a tracked vehicle: turret yaw and gun pitch");
  assert.equal(P.apc.ctl, 4, "a wheeled one: and the two steering controllers");
  assert.equal(P.heli.ctl, 0);
  assert.equal(P.buggy.crew, true, "the buggy's crew are body parts");
  assert.equal(P.tank.points.filter((q) => q.kind === "muzzle").length, 3, "cannon, coaxial MG, pintle MG");
  for (const [k, p] of Object.entries(P)) assert.equal(p.points.filter((q) => q.kind === "eye").length, p.nSeats, `${k}: one eye for each seat`);
  assert.equal(P.apc.points.filter((q) => q.kind === "exit").length, 6, "the APC's ramp exits");
  assert.equal(P.arty.seq + 1, 9, "nine sequences up to fire_top");
});
