// The hit marker's rules (src/include/st_hitmark.inc), run as they are written, and that the client reads the same numbers.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src/include/st_hitmark.inc");
const HM = Object.fromEntries([...inc.matchAll(/#define (ST_HM_\w+)\s+(\d+)/g)].map((m) => [m[1], +m[2]]));
const rule = (name) => {
  const m = new RegExp(`stock (?:bool:)?${name}\\(([^)]*)\\)\\n\\{([\\s\\S]*?)\\n\\}`).exec(inc);
  const args = m[1].split(",").map((a) => a.trim().replace(/^const /, "").replace(/^\w+:/, "").replace("[]", ""));
  const code = m[2].replace(/equal\((\w+), ("[^"]*"), \d+\)/g, "$1.startsWith($2)").replace(/equal\((\w+), ("[^"]*")\)/g, "($1 === $2)");
  return (...a) => new Function(...args, "HM", `with (HM) { ${code} }`)(...a, HM);
};
const kind = rule("St_HmKind"), force = rule("St_HmForce"), better = rule("St_HmBetter"), byte = rule("St_HmByte"), own = rule("St_HmOwnShot");

test("a man, his head, a machine, and armour that shrugs it off", () => {
  assert.equal(kind(31, 31, false, false, false), HM.ST_HM_HIT);
  assert.equal(kind(62, 49, false, true, false), HM.ST_HM_HEAD);
  assert.equal(kind(31, 0, false, false, false), HM.ST_HM_DULL, "a shield took it");
  assert.equal(kind(31, 3.1, true, false, false), HM.ST_HM_DULL, "a rifle on a tank");
  assert.equal(kind(31, 15.5, true, false, false), HM.ST_HM_ARMOUR, "a rifle on a light vehicle");
  assert.equal(kind(400, 380, true, false, false), HM.ST_HM_ARMOUR, "a shell on a tank");
  assert.equal(kind(0, 0, false, false, false), HM.ST_HM_NONE);
});

test("a kill keeps its kind", () => {
  assert.equal(kind(31, 5, false, false, true), HM.ST_HM_KILL | HM.ST_HM_HIT);
  assert.equal(kind(62, 5, false, true, true), HM.ST_HM_KILL | HM.ST_HM_HEAD);
  assert.equal(kind(31, 2, true, false, true), HM.ST_HM_KILL | HM.ST_HM_ARMOUR, "the last scratch of a tank is a kill too");
});

test("the better of two hits is shown: kill, head, body, machine, dull", () => {
  const order = [HM.ST_HM_NONE, HM.ST_HM_DULL, HM.ST_HM_ARMOUR, HM.ST_HM_HIT, HM.ST_HM_HEAD, HM.ST_HM_KILL | HM.ST_HM_ARMOUR];
  for (let i = 1; i < order.length; i++) {
    assert.equal(better(order[i - 1], order[i]), order[i]);
    assert.equal(better(order[i], order[i - 1]), order[i]);
  }
});

test("the byte holds the kind, the kill and the force, and fits", () => {
  for (const k of [1, 2, 3, 4, 10, 11, 12]) {
    for (const f of [0, 1, 2, 3]) {
      const b = byte(k, f);
      assert.ok(b > 0 && b < 64);
      assert.equal(b & 15, k);
      assert.equal(b >> 4, f);
    }
  }
  assert.deepEqual([0, 14.9, 15, 39, 40, 89, 90, 500].map((d) => force(d)), [0, 0, 1, 1, 2, 2, 3, 3]);
});

test("what works without him tells him nothing", () => {
  for (const c of ["h9_veh_shell", "h9_veh_artyshell", "h9_veh_tank", "grenade", "shrapnel", "h9_mechrocket_light", "h9_mechrocket", "Satchel"]) {
    assert.ok(own(c), c);
  }
  for (const c of ["turret", "turret_bullet", "st_mine", "st_lance", "st_building", "worldspawn", ""]) {
    assert.ok(!own(c), c);
  }
});

test("the plugin reads the health before st_loadout and st_build take the hit over", () => {
  const list = read("H9XASH/ts/addons/amxmodx/configs/plugins.ini").split("\n").map((l) => l.trim());
  assert.ok(list.indexOf("st_hitmark.amxx") > 0);
  for (const p of ["st_loadout.amxx", "st_build.amxx", "st_sentry.amxx", "st_shield.amxx", "st_mech.amxx", "st_vff.amxx"]) {
    const at = list.indexOf(p);
    assert.ok(at < 0 || at > list.indexOf("st_hitmark.amxx"), p);
  }
});

test("the client reads the same numbers", () => {
  const h = read("reTS/cl_dll/h9_hitmark_calc.h");
  const c = Object.fromEntries([...h.matchAll(/\b(OP_HITMARK|DULL|ARMOUR|HIT|HEAD|KILL) = (\d+)/g)].map((m) => [m[1], +m[2]]));
  assert.equal(c.OP_HITMARK, HM.ST_HM_OP);
  for (const k of ["DULL", "ARMOUR", "HIT", "HEAD", "KILL"]) {
    assert.equal(c[k], HM["ST_HM_" + k], k);
  }
});

test("a player in any slot is served: bots fill the low ones, people come after them", () => {
  const src = read("src/st_hitmark.sma");
  assert.ok(+/#define HM_SLOTS\s+(\d+)/.exec(src)[1] >= 129);
  assert.ok(!/\[33\]/.test(src), "no array of 32 players");
});
