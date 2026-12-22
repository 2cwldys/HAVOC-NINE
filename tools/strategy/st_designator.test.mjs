// STRATEGY's target designator without a game: include\st_designator.inc itself, turned into JavaScript, run against the cases below.
//
//   node --test tools/strategy/st_designator.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...f) => fs.readFileSync(path.join(ROOT, ...f), "latin1");

function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if .*$|^\s*#endinput.*$|^#endif.*$/gm, "").replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)\s*$/gm, "const $1 = $2;");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^bool:/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  t = t.replace(/\(([^()]+)\) \/ (\w+)/g, "Math.trunc(($1) / $2)");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("the include holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const D = toJs(read("src", "include", "st_designator.inc"));

test("a point is marked within reach and through no more haze than one can see through", () => {
  assert.equal(D.St_DesReach(8000, 0, D.ST_DES_FAR), true);
  assert.equal(D.St_DesReach(8001, 0, D.ST_DES_FAR), false);
  assert.equal(D.St_DesReach(1800, 1790, D.ST_DES_BOT_FAR), false);
  assert.equal(D.St_DesReach(1700, 1790, D.ST_DES_BOT_FAR), true);
});

test("a bot marks nothing without a gun that reaches it, and nothing beside its own side", () => {
  for (const kind of [D.ST_DES_BUILDING, D.ST_DES_VEHICLE, D.ST_DES_GROUP]) {
    assert.equal(D.St_DesWorth(kind, 5, 1000, false, false), -1);
    assert.equal(D.St_DesWorth(kind, 5, 1000, true, true), -1);
    assert.ok(D.St_DesWorth(kind, 5, 1000, true, false) > 0);
  }
});

test("two men are not worth a shell, three are; a big group beats a vehicle, a vehicle a building", () => {
  assert.equal(D.St_DesWorth(D.ST_DES_GROUP, 2, 500, true, false), -1);
  assert.ok(D.St_DesWorth(D.ST_DES_GROUP, 3, 500, true, false) > 0);
  const at = (kind, men) => D.St_DesWorth(kind, men, 1500, true, false);
  assert.ok(at(D.ST_DES_GROUP, 5) > at(D.ST_DES_VEHICLE, 0));
  assert.ok(at(D.ST_DES_VEHICLE, 0) > at(D.ST_DES_BUILDING, 0));
  assert.equal(at(D.ST_DES_GROUP, 30), at(D.ST_DES_GROUP, 6));
});

test("a mark lapses; a bot's goes with its target or when its own side comes near; a person's stays his", () => {
  assert.equal(D.St_DesDrop(D.ST_DES_LIFE, true, false, 0, false), D.ST_DD_TIME);
  assert.equal(D.St_DesDrop(D.ST_DES_LIFE, false, false, 0, false), D.ST_DD_TIME);
  assert.equal(D.St_DesDrop(5, true, true, 0, false), D.ST_DD_GONE);
  assert.equal(D.St_DesDrop(5, true, false, D.ST_DES_MOVED + 1, false), D.ST_DD_GONE);
  assert.equal(D.St_DesDrop(5, true, false, 0, true), D.ST_DD_FRIENDS);
  assert.equal(D.St_DesDrop(5, true, false, 0, false), D.ST_DD_STAYS);
  assert.equal(D.St_DesDrop(5, false, true, 9999, true), D.ST_DD_STAYS);
});

test("the bot at the gun: only in range, never beside its own side, a designator's mark first, and it does not swing to and fro", () => {
  const gun = (order, dist, friends = false, laid = false) => D.St_DesGun(order, dist, 2000, 10000, friends, laid);
  assert.equal(gun(true, 1999), -1);
  assert.equal(gun(true, 10001), -1);
  assert.equal(gun(true, 5000, true), -1);
  assert.ok(gun(true, 5000) > gun(false, 5000, false, true));
  assert.ok(gun(true, 5000, false, true) > gun(true, 5000));
});

test("the shell's reach and spread fit inside the distance kept from its own side, and the slots are clear of the AI commander's", () => {
  const veh = read("src", "st_vehicles.sma"), num = (name) => Number(new RegExp(`"${name}",\\s*"(\\d+)"`).exec(veh)[1]);
  assert.ok(D.ST_DES_FRIENDS >= num("st_arty_radius") + num("st_arty_spread"));
  const ai = [...read("src", "st_aicmdr.sma").matchAll(/^#define SA_M_\w+\s+(\d+)/gm)].map((m) => Number(m[1]));
  assert.ok(ai.length > 0 && Math.max(...ai) < D.ST_DES_SLOT_LOW);
});

test("the plugin and the game library agree on what a piece that drives looks like", () => {
  const list = /enum\s*\{\s*(PILOT_OFF[\s\S]*?)\}/.exec(read("reTS", "dlls", "h9_vehicle_drive.h"))[1].split(",").map((s) => s.trim());
  const mine = Number(/#define DS_PILOT_DRIVE\s+(\d+)/.exec(read("src", "st_designator.sma"))[1]);
  assert.equal(list.indexOf("PILOT_DRIVE"), mine);
});
