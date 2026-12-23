// The Anti-Tank Gun with four sides (st_build.sma, st_side.inc): each side's own skin, whom it shoots at, how many a side has.
//
//   node --test tools/strategy/st_atgun_sides.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const root = new URL("../../", import.meta.url), read = (f) => fs.readFileSync(new URL(f, root), "latin1").replace(/\r\n/g, "\n");
const sma = read("src/st_build.sma"), side = read("src/include/st_side.inc"), field = read("src/include/st_field.inc"), tower = read("src/include/st_tower.inc"), api = read("src/include/st_api.inc");
const K = Object.fromEntries([...(field + api).matchAll(/^#define (ST_(?:KIND|BSTATE|VEH)_\w+)\s+(\d+)/gm)].map((m) => [m[1], Number(m[2])]));
/** A Pawn function of these files as a JavaScript one. */
const take = (text, head) => {
  const i = text.indexOf(`\n${head}(`), body = text.slice(i + 1, text.indexOf("\n}", i) + 2);
  assert.ok(i >= 0, head);
  return body.replace(/^(?:stock )?(?:\w+:)?/, "function ").replace(/\/\/.*$/gm, "").replace(/case ([\d, ]+):/g, (_, l) => l.split(",").map((n) => `case ${n.trim()}:`).join(" "))
    .replace(/new Float:pilot\[3\];/, "let pilot = [0, 0, 0];").replace(/\bnew /g, "let ").replace(/\b(?:Float|bool):/g, "").replace(/&(?=\w+[,)])/g, "")
    .replace("st_vehicle_info(h, body, type, side, alive, crew, hp, hpmax)", "([body, type, side, alive, crew, hp, hpmax] = vehicle, true)");
};
const names = Object.keys(K), values = Object.values(K);
const make = (sides, g, vehicle = []) => new Function("St_Sides", "g_side", "g_kind", "g_state", "g_prev", "g_ent", "g_kmodel", "g_kart", "SB_MAX", "vehicle", "g_maxplayers", "equal", "pev_valid", "pev", "pev_vuser4", "pev_euser1", "is_user_alive", ...names,
  [take(side, "stock bool:St_IsEnemy"), take(side, "stock bool:St_IsSide"), take(side, "stock bool:St_IsFoe"), take(field, "stock St_StageSkin"), take(field, "stock bool:St_KindBarricade"), take(tower, "stock St_AtRank"), take(sma, "build_skin"), take(sma, "at_rank"),
    take(sma, "side_counts")].join("\n") + "\nreturn { build_skin, at_rank, side_counts };")(() => sides, g.side, g.kind, g.state ?? [], g.prev ?? [], g.ent ?? [], ["", ...Array(30).fill("m")], ["", ...Array(30).fill("m")], g.side.length, vehicle, 32, (a, b) => a === b, () => true, () => 0, 0, 0, () => true, ...values);

test("each of four sides has a gun of its own colour, whole, damaged and as a wreck", () => {
  const f = make(4, { side: [1, 2, 3, 4], kind: Array(4).fill(K.ST_KIND_ATGUN) }), seen = new Set();
  for (let s = 0; s < 4; s++) for (const [stage, look] of [[0, 0], [1, 1], [2, 1], [3, 2]]) {
    assert.equal(f.build_skin(s, stage), 3 * (s + 1) + look, `side ${s + 1}, stage ${stage}`);
    seen.add(f.build_skin(s, stage));
  }
  assert.equal(seen.size, 12);
});

test("the MG Tower of side 3 or 4 is sent in nobody's skin, as before (its model has two sides' paint; the client paints it)", () => {
  const f = make(4, { side: [1, 2, 3, 4], kind: Array(4).fill(K.ST_KIND_TOWER) });
  assert.deepEqual([0, 1, 2, 3].map((s) => f.build_skin(s, 0)), [3, 6, 0, 0]);
});

test("it shoots at every other side's vehicles and never at its own or nobody's", () => {
  for (const sides of [2, 4]) for (let mine = 1; mine <= sides; mine++) for (let theirs = 0; theirs <= 4; theirs++) {
    const f = make(sides, { side: [mine], kind: [K.ST_KIND_ATGUN] }, [50, K.ST_VEH_TANK, theirs, true, 1, 100, 100]);
    assert.equal(f.at_rank(0, 1, 0) > 0, theirs >= 1 && theirs <= sides && theirs !== mine, `${sides} sides: ${mine} at ${theirs}`);
  }
});

test("each side has its own count of them", () => {
  const g = { side: [1, 1, 2, 3, 3, 3, 4], kind: Array(7).fill(K.ST_KIND_ATGUN), state: Array(7).fill(K.ST_BSTATE_DONE), prev: [], ent: Array(7).fill(1) };
  assert.deepEqual([1, 2, 3, 4].map((s) => make(4, g).side_counts(s, K.ST_KIND_ATGUN, 0, 0)), [2, 1, 3, 1]);
});

test("mp.dll is told the soldiers of sides 3 and 4: their own model, else their faction's Assault, else none", () => {
  const body = sma.slice(sma.indexOf("\nside_men()") + 1, sma.indexOf("\n}", sma.indexOf("\nside_men()")) + 2);
  assert.match(body, /side = 3; side <= St_Sides\(\)/);
  assert.match(body, /st_side_soldier_model\(side[\s\S]*st_faction_path\(side[\s\S]*"class"[\s\S]*"Assault"[\s\S]*server_cmd\("h9_veh_soldier %d/);
  assert.equal(sma.split("side_men();").length, 2, "called once, as a phase begins");
  assert.match(read("reTS/dlls/h9_vehicle.cpp"), /pfnAddServerCommand\("h9_veh_soldier", CmdSoldier\)/);
});

test("the model has a skin for each: nobody, blue, red, yellow, green, three of each", (t) => {
  const f = fs.readFileSync(new URL("export-weapons/strategy/buildings/atgun/st_atgun.mdl", root));
  if (f.toString("latin1", 0, 4) !== "IDST") return t.skip("the model is an LFS pointer here");
  const at = (o) => f.readInt32LE(o), n = at(180), refs = at(192), fams = at(196), name = (i) => f.toString("latin1", at(184) + i * 80, at(184) + i * 80 + 64).split("\0")[0];
  assert.equal(fams, 15);
  const of = (s) => Array.from({ length: refs }, (_, i) => name(f.readInt16LE(at(200) + (s * refs + i) * 2))).join(" ");
  for (const [k, word] of ["", "blue", "red", "yellow", "green"].entries()) for (let stage = 0; stage < 3; stage++) {
    const own = of(3 * k + stage);
    for (const other of ["blue", "red", "yellow", "green"]) assert.equal(own.includes(other), other === word, `skin ${3 * k + stage}: ${own}`);
  }
  assert.ok(n > 0);
});
