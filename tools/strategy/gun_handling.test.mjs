// The ten guns' balance (docs/STRATEGY.txt 10.2a), by the player model of gun_handling.mjs and the numbers in ts_weapon_info.cpp.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { DIST, best, bloom, guns, kill } from "./gun_handling.mjs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "../..");
const G = guns(readFileSync(join(ROOT, "reTS/dlls/ts_weapon_info.cpp"), "utf8"));

test("all ten guns are read", () => assert.equal(Object.keys(G).length, 10));

test("a held trigger opens the spread, five rounds hardly, and a third of a second closes it again", () => {
  for (const n of ["Halcyon", "Ripsaw", "Kestrel", "Jackal", "Monsoon", "Mauler"]) {
    const b = bloom(G[n], 20);
    assert.ok(b[4] < b[0] + 0.006, `${n} after five`);
    assert.ok(b[19] > b[0] + 0.006 && b[19] < 0.045, `${n} after twenty: ${b[19]}`);
    assert.ok((b[19] - b[0]) / 0.1 < 0.34, `${n} closes`);
  }
});

test("at long range short bursts beat the held trigger", () => {
  for (const n of ["Halcyon", "Ripsaw", "Monsoon", "Mauler"]) {
    assert.ok(best(G[n], 2500)[0] < 0.8 * (kill(G[n], 2500, 999, 0) ?? 10), n);
  }
});

test("the two sides' guns of one role are within 0.35 s or 45% of each other at every distance", () => {
  for (const [msr, ins] of [["Halcyon", "Ripsaw"], ["Kestrel", "Jackal"], ["Monsoon", "Mauler"], ["Meridian", "Vulture"]]) {
    for (const d of DIST) {
      const a = best(G[msr], d)[0], b = best(G[ins], d)[0];
      assert.ok(Math.abs(a - b) <= Math.max(0.35, 0.45 * Math.min(a, b)), `${msr} ${a.toFixed(2)} against ${ins} ${b.toFixed(2)} at ${d}`);
    }
  }
});

test("each role has its distance", () => {
  const t = (n, d) => best(G[n], d)[0];
  assert.ok(t("Kestrel", 1500) > 2 * t("Halcyon", 1500), "a submachine gun is no rifle at 1500");
  assert.ok(t("Halcyon", 1500) < t("Monsoon", 1500), "the rifle is the truer gun");
  assert.ok(t("Breaker", 300) < 0.6 && t("Breaker", 1500) > 3, "the shotgun is for rooms");
  assert.ok(G.Meridian.damage < 100 && G.Vulture.damage < 100, "no rifle kills a healthy man with one round in the body");
  assert.ok(G.Meridian.damage * 2 > 100 && G.Vulture.damage * 2 > 100, "in the head it does");
});
