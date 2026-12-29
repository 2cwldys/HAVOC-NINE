// The sentries' and towers' fire heard far away (src/include/st_farfire.inc): the message is what client.dll reads, and all of it is covered.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src/include/st_farfire.inc"), calc = read("reTS/cl_dll/h9_farfire_calc.h");
const def = (n) => +new RegExp(`#define ${n}\\s+([\\d.]+)`).exec(inc)[1];
const shots = (rate) => Math.min(16, Math.max(1, Math.round(rate * def("ST_FF_SECS"))));

test("client.dll knows the message and begins where the plugin does", () => {
  assert.equal(def("ST_FF_OP"), +/OP_FARFIRE = (\d+)/.exec(calc)[1]);
  assert.equal(def("ST_FF_NEAR"), 0.4 * +/NEAR_GUN = ([\d.]+)f/.exec(calc)[1]);
  assert.match(inc, /write_byte\(ST_FF_OP\);\s+write_short\(ent\);(\s+engfunc\(EngFunc_WriteCoord, from\[\d\]\);){3}\s+write_byte\(St_FfShots\(rate\)\);\s+write_byte\(/);
  const read18 = /bool H9Far_Msg[\s\S]*?\n\}/.exec(read("reTS/cl_dll/h9_farfire.cpp"))[0];
  assert.deepEqual([...read18.matchAll(/READ_(BYTE|SHORT|COORD)\(\)/g)].map((m) => m[1]), ["BYTE", "SHORT", "COORD", "BYTE", "BYTE"]);
});

test("no other H9StNote op has its number", () => {
  const ops = [];
  for (const f of fs.readdirSync(path.join(ROOT, "src/include")).filter((f) => /^(st|ts)_.*\.inc$/.test(f)))
    for (const m of read("src/include/" + f).matchAll(/#define \w*OP\s+18\b/g)) ops.push(f);
  for (const f of fs.readdirSync(path.join(ROOT, "src")).filter((f) => /^(st|ts)_.*\.sma$/.test(f)))
    for (const m of read("src/" + f).matchAll(/#define \w*OP_\w+\s+18\b/g)) ops.push(f);
  assert.deepEqual(ops, ["st_farfire.inc"]);
});

test("a message holds half a second of fire", () => {
  assert.equal(shots(8), 4);
  assert.equal(shots(4), 2);
  assert.equal(shots(0.5), 1);
  assert.equal(shots(100), 16);
});

test("each of the three places that sound a shot tells of it", () => {
  assert.equal([...read("src/st_build.sma").matchAll(/SB_SND_FIRE, 0\.8[^\n]*\n\s*St_FarFire\(/g)].length, 2);
  assert.match(read("src/st_sentry.sma"), /g_fire_snd\[random[^\n]*\n\s*St_FarFire\(/);
});
