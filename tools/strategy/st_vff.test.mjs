// Vehicle friendly fire (cvar st_vehicle_ff, src/include/st_vff.inc): what is a vehicle's fire and what becomes of a friendly hit.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const read = (p) => fs.readFileSync(path.join(ROOT, p), "latin1").replace(/\r\n/g, "\n");
const inc = read("src/include/st_vff.inc");
const ST = Object.fromEntries([...inc.matchAll(/#define (ST_VFF\w*)\s+(\([^)]*\)|\d+)/g)].map((m) => [m[1], Function(`return ${m[2]}`)()]));
// a rule stock of the include, run as it is written
const body = (name) => {
  const m = new RegExp(`stock ${name}\\(([^)]*)\\)\\n\\{([\\s\\S]*?)\\n\\}`).exec(inc);
  const args = m[1].split(",").map((a) => a.trim().replace(/^(const )?(bool:)?/, "").replace("[]", ""));
  const code = m[2].replace(/equal\((\w+), ("[^"]*"), \d+\)/g, "$1.startsWith($2)").replace(/equal\((\w+), ("[^"]*")\)/g, "($1 === $2)");
  return new Function(...args, "ST", `with (ST) { ${code} }`);
};
const kind = (cls, bits) => body("St_VffKind")(cls, bits, ST);
const vff = (ff, k, shot, victim, own) => body("St_Vff")(ff, k, shot, victim, own, ST);
const BULLET = 1 << 1, BLAST = 1 << 6, CRUSH = 1;

test("shells, guns and wheels are vehicle fire; a vehicle blowing up and a rifle are not", () => {
  assert.equal(kind("h9_veh_shell", BLAST), ST.ST_VFF_SHELL);
  assert.equal(kind("h9_veh_artyshell", BLAST), ST.ST_VFF_SHELL);
  assert.equal(kind("h9_veh_tank", BULLET), ST.ST_VFF_GUN);
  assert.equal(kind("h9_veh_buggy", CRUSH), ST.ST_VFF_WHEELS);
  assert.equal(kind("h9_veh_tank", BLAST), ST.ST_VFF_NONE);
  assert.equal(kind("player", BULLET), ST.ST_VFF_NONE);
});

test("st_vehicle_ff 0 blocks a friendly hit, 1 lets it through", () => {
  for (const k of [ST.ST_VFF_SHELL, ST.ST_VFF_GUN, ST.ST_VFF_WHEELS]) {
    assert.equal(vff(0, k, 1, 1, false), ST.ST_VFF_BLOCK);
    assert.equal(vff(1, k, 2, 2, false), ST.ST_VFF_THROUGH);
  }
});

test("an enemy hit, the firer's own splash, an unknown side and other damage keep the game's rules", () => {
  for (const ff of [0, 1]) {
    assert.equal(vff(ff, ST.ST_VFF_SHELL, 1, 2, false), ST.ST_VFF_AS_IS);
    assert.equal(vff(ff, ST.ST_VFF_SHELL, 1, 1, true), ST.ST_VFF_AS_IS);
    assert.equal(vff(ff, ST.ST_VFF_GUN, 0, 0, false), ST.ST_VFF_AS_IS);
    assert.equal(vff(ff, ST.ST_VFF_NONE, 1, 1, false), ST.ST_VFF_AS_IS);
  }
});

test("all four sides: a friendly hit is one of the same side, a number out of range keeps the game's rules", () => {
  for (const k of [ST.ST_VFF_SHELL, ST.ST_VFF_GUN, ST.ST_VFF_WHEELS]) for (let shot = -1; shot <= 6; shot++) for (let victim = -1; victim <= 6; victim++) {
    const friendly = shot >= 1 && shot <= 4 && shot === victim;
    assert.equal(vff(0, k, shot, victim, false), friendly ? ST.ST_VFF_BLOCK : ST.ST_VFF_AS_IS, `${shot} on ${victim}`);
    assert.equal(vff(1, k, shot, victim, false), friendly ? ST.ST_VFF_THROUGH : ST.ST_VFF_AS_IS, `${shot} on ${victim}`);
  }
  assert.match(inc, /side >= 1 && side <= ST_VFF_SIDES && side != victim_side;/);
});

test("the cvar is off by default, shipped off, and every plugin that keeps a health applies the rule", () => {
  assert.match(read("src/st_vff.sma"), /register_cvar\("st_vehicle_ff", "0"\)/);
  for (const f of ["H9XASH/ts/addons/amxmodx/configs/ts_strategy.cfg", "H9XASH/presets/ts_strategy.Strategy.cfg"]) assert.match(read(f), /^st_vehicle_ff 0$/m);
  for (const f of ["src/st_build.sma", "src/st_sentry.sma", "src/st_mech.sma"]) assert.match(read(f), /St_VffHit\(/);
});
