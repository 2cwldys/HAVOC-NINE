// The ten guns' balance (docs/STRATEGY.txt 10.2a), by the player model of gun_handling.mjs and the numbers in ts_weapon_info.cpp.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { DIST, aims, best, bloom, guns, kill, stance } from "./gun_handling.mjs";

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

const A = aims();
const at = (n, how, d) => best(stance(G[n], A[n], how), d)[0];

test("aiming (h9_aim.h): every gun has its row, the sniper rifles none of it", () => {
  assert.deepEqual(Object.keys(A).sort(), Object.keys(G).sort());
  assert.deepEqual(Object.keys(A).filter((n) => !A[n].aims), ["Meridian", "Vulture"]);
});

test("aimed is worth it at long range and no better in a room, running from the hip costs", () => {
  for (const n of ["Halcyon", "Ripsaw", "Kestrel", "Jackal", "Monsoon", "Mauler", "Warden"]) {
    assert.ok(at(n, "aim", 1500) < 0.85 * at(n, "hip", 1500), `${n} aimed at 1500`);
    assert.ok(at(n, "hip", 300) - at(n, "aim", 300) < 0.05, `${n} aimed at 300`);
    assert.ok(at(n, "run", 1500) > 1.7 * at(n, "hip", 1500), `${n} running at 1500`);
    assert.ok(at(n, "run", 300) < at(n, "hip", 300) + 0.1, `${n} running at 300`);
  }
});

test("aimed, and running, the two sides stay within 0.35 s or 45% of each other, and each role keeps its distance", () => {
  for (const [msr, ins] of [["Halcyon", "Ripsaw"], ["Kestrel", "Jackal"], ["Monsoon", "Mauler"]])
    for (const how of ["aim", "run"])
      for (const d of DIST) {
        const a = at(msr, how, d), b = at(ins, how, d);
        assert.ok(Math.abs(a - b) <= Math.max(0.35, 0.45 * Math.min(a, b)), `${how}: ${msr} ${a.toFixed(2)} against ${ins} ${b.toFixed(2)} at ${d}`);
      }
  assert.ok(at("Kestrel", "aim", 2500) > 3 * at("Halcyon", "aim", 2500), "an aimed submachine gun is still no rifle");
  assert.ok(at("Halcyon", "aim", 2500) < at("Monsoon", "aim", 2500), "nor a machine gun");
});

test("the designator knows the aim's bit", () => {
  const on = /IU3_ON = (\d+)/.exec(readFileSync(join(ROOT, "reTS/common/h9_aim.h"), "utf8"))[1];
  assert.equal(/#define DS_AIMING\s+(\d+)/.exec(readFileSync(join(ROOT, "src/st_designator.sma"), "utf8"))[1], on);
});
