// STRATEGY's vehicles without a game: include\st_factory.inc itself (the designs' weight, cost, speed and heat, the checks, the stock
// designs, the factory's caps and queue, requests and the reservation, refits, the command truck's deploy, the AI's seats), turned
// into JavaScript and run against the cases below.
//
//   node --test tools/strategy/st_factory.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_factory.amxx and st_build.amxx are compiled from. st_factory.inc keeps to st_field.inc's subset, plus local arrays
// ("new d[ST_DES_CELLS];", turned into a zeroed array): a stock it cannot turn fails the first test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_factory.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_factory.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_factory.inc keeps to) into JavaScript: the defines become constants, the stocks functions, "(a) / b" a whole number. */
export function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^const\s+/, "").replace(/^bool:/, "").replace(/\[\]$/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew (\w+)\[(\w+)\];/g, "let $1 = Array($2).fill(0);");
  t = t.replace(/'(.)'/g, (m, c) => String(c.charCodeAt(0))).replace(/"([^"]*)"/g, 'S("$1")'); // char literals are codes, strings are zero-ended arrays of them
  t = "const S = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);\n" + t;
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  t = t.replace(/\(([^()]*)\) \/ (\w+)/g, "Math.floor(($1) / $2)");
  if (/[^/*]\/[^/*]/.test(t.replace(/Math\.floor\(\([^()]*\) \/ \w+\)/g, ""))) throw new Error("st_factory.inc divides in a form this test cannot turn");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("st_factory.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const R = toJs(fs.readFileSync(INC, "latin1"));
const ALL = (1 << 20) - 2; // every research item done
const stock = (n) => { const d = new Array(R.ST_DES_CELLS).fill(0); assert.equal(R.St_StockDesign(n, d), 1); return d; };
const design = (c, e, f, s, r, w1 = 0, w2 = 0, w3 = 0) => { const d = new Array(R.ST_DES_CELLS).fill(0); R.St_DesignSet(d, c, e, f, s, r, w1, w2, w3); return d; };

test("the include turns into JavaScript, every rule there", () => {
  for (const f of ["St_ChassisCost", "St_ChassisHull", "St_ChassisMaxWt", "St_ChassisTop", "St_ChassisSlot", "St_ChassisSlots", "St_ChassisPlates",
    "St_ChassisHeatOut", "St_ChassisBuild", "St_ChassisNeeds", "St_ChassisType", "St_ChassisCap", "St_ChassisTank", "St_EngineCostPct", "St_EnginePower",
    "St_EngineHeatPct", "St_EngineRearPct", "St_EngineStall", "St_EngineNeeds", "St_WeaponSize", "St_WeaponWeight", "St_WeaponCost", "St_WeaponHeat",
    "St_WeaponNeeds", "St_PlateQuarters", "St_PlateCost", "St_PlateArmour", "St_PlateNeeds", "St_DefenceWeight", "St_DefenceCost", "St_DefenceNeeds",
    "St_ChassisDefence", "St_DesignPlates", "St_DesignWeight", "St_DesignCost", "St_SpeedFactor", "St_DesignTop", "St_DesignHeat", "St_DesignHeatOut",
    "St_DesignOverheat", "St_DesignBuildSecs", "St_DesignArmour", "St_HasResearch", "St_DesignCheck", "St_DesignSame", "St_DesignChanges",
    "St_DesignCopy", "St_DesignSet", "St_StockDesign", "St_StockOf", "St_VehOverallCap", "St_VehCapOk", "St_QueueRoom", "St_BuildLeft", "St_BuildPct",
    "St_RequestWhy", "St_OpenBuyWhy", "St_OpenNeedsApproval", "St_VehListAllows", "St_VehKeyChassis", "St_RequestLives", "St_ReserveAllows", "St_RefitPrice", "St_RefitRefund", "St_RefitNeedsApproval", "St_RefitSecs", "St_RefitAllowed",
    "St_TruckDeployWhy", "St_TruckUndeployWhy", "St_TruckReachWhy", "St_TruckStep", "St_TruckHQ", "St_TruckMoves", "St_TruckDriver", "St_VehSeats", "St_VehSeatRole",
    "St_AiSeat", "St_AiGunSeat", "St_AiSeatOf"]) {
    assert.equal(typeof R[f], "function", f);
  }
  assert.equal(R.ST_DES_CELLS, 11);
});

test("the stock designs price, weigh and run as 8.9.7 says", () => {
  // design, cost, weight in half-tons, top speed
  const rows = [
    [R.ST_STOCK_BUGGY, 136, 2], [R.ST_STOCK_APC, 410, 9], [R.ST_STOCK_LIGHT, 620, 13], [R.ST_STOCK_TANK, 826, 18],
    [R.ST_STOCK_HEAVY, 1100, 26], [R.ST_STOCK_ARTILLERY, 700, 14], [R.ST_STOCK_TRANSPORT, 790, 5], [R.ST_STOCK_GUNSHIP, 1120, 11],
    [R.ST_STOCK_WALKER, 530, 0], [R.ST_STOCK_VTOL, 1490, 12],
  ];
  for (const [n, cost, wt] of rows) {
    const d = stock(n);
    assert.equal(R.St_DesignCost(d), cost, "stock " + n + " costs " + cost);
    assert.equal(R.St_DesignWeight(d), wt, "stock " + n + " weighs " + wt / 2 + " t");
    assert.ok(R.St_DesignWeight(d) <= R.St_ChassisMaxWt(d[R.ST_DES_CHASSIS]), "within its max");
    assert.equal(R.St_StockOf(d), n);
  }
  assert.equal(R.St_StockDesign(99, new Array(8).fill(0)), 0);
  // the stock Tank: 9 of 16 t on a Standard engine, 480 x (1.25 - 0.5 x 0.5625) = 465 (8.10.1)
  assert.equal(R.St_DesignTop(stock(R.ST_STOCK_TANK)), 465);
  // the APC: 4.5 of 10 t, 600 x 1.025 = 615
  assert.equal(R.St_DesignTop(stock(R.ST_STOCK_APC)), 615);
  assert.equal(R.St_ChassisHull(R.ST_CH_MEDIUM), 2200);
  assert.equal(R.St_DesignArmour(stock(R.ST_STOCK_TANK), 0), 600, "4 plates in front");
  assert.equal(R.St_DesignArmour(stock(R.ST_STOCK_TANK), 2), 150);
});

test("speed (8.9.2): a Standard engine at half weight runs at the chassis's speed, fully loaded at 0.75, kept between 0.4 and 1.15", () => {
  assert.equal(R.St_SpeedFactor(100, 8, 16), 1000);
  assert.equal(R.St_SpeedFactor(100, 16, 16), 750);
  assert.equal(R.St_SpeedFactor(135, 0, 16), 1150, "Fusion, empty: held to 1.15");
  assert.equal(R.St_SpeedFactor(80, 40, 16), 400, "overloaded Economy: held to 0.4");
  const fast = design(R.ST_CH_LIGHT, R.ST_EN_PERFORMANCE, 0, 0, 0, R.ST_WP_MG);
  assert.equal(R.St_DesignTop(fast), 690, "a light tank stripped, Performance: 1.15 of 600");
});

test("heat (8.9.5): the MG alone never overheats; a heavy tank on cannon, missiles and heavy MG does in about 12 seconds", () => {
  const mg = design(R.ST_CH_APC, R.ST_EN_STANDARD, 0, 0, 0, R.ST_WP_MG);
  assert.equal(R.St_DesignHeat(mg), 36);
  assert.equal(R.St_DesignOverheat(mg), -1);
  const hot = design(R.ST_CH_HEAVY, R.ST_EN_STANDARD, 4, 2, 1, R.ST_WP_CANNON, R.ST_WP_MISSILE, 0);
  // a heavy tank's slots are L, M, S: the heavy MG goes in the M slot in the sheet's example; here the missile does, and the MG the S
  const sheet = design(R.ST_CH_HEAVY, R.ST_EN_STANDARD, 4, 2, 1, R.ST_WP_CANNON, R.ST_WP_HMG, R.ST_WP_MG);
  assert.equal(R.St_DesignHeatOut(sheet), 100, "10 a second");
  assert.equal(R.St_DesignHeat(hot), 110);
  assert.equal(R.St_DesignOverheat(hot), 100, "11 a second over 10 out: 100 seconds from cold");
  const all = design(R.ST_CH_HEAVY, R.ST_EN_STANDARD, 4, 2, 1, R.ST_WP_CANNON, R.ST_WP_MISSILE, R.ST_WP_GL);
  assert.equal(R.St_DesignOverheat(all), 14, "cannon, missiles and a grenade launcher: 17 a second against 10 out, 7 net");
  assert.equal(R.St_DesignHeatOut(design(R.ST_CH_HEAVY, R.ST_EN_FUSION, 0, 0, 0)), 150, "Fusion: x1.5");
  assert.equal(R.St_DesignHeatOut(design(R.ST_CH_HEAVY, R.ST_EN_PERFORMANCE, 0, 0, 0)), 80, "Performance: x0.8");
});

test("a design's checks (8.9.1 to 8.9.4, 8.9.8): weight, plates, slots, research, the vehicles there are", () => {
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_TANK), ALL, true, true), R.ST_DCHK_OK);
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_TANK), 0, true, true), R.ST_DCHK_RESEARCH, "Heavy Chassis not done");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_TANK), 1 << 6, true, true), R.ST_DCHK_OK, "Heavy Chassis done");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_HEAVY), 1 << 6, true, true), R.ST_DCHK_RESEARCH, "the heavy tank needs Heavy Hull");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_APC), 0, true, true), R.ST_DCHK_OK, "the APC needs only a factory");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_BUGGY), 0, true, true), R.ST_DCHK_OK, "the buggy needs only a factory (M3, third pass)");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_GUNSHIP), ALL, true, true), R.ST_DCHK_OK, "the gunship is built at the Helipad");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_TRANSPORT), ALL, true, true), R.ST_DCHK_OK, "the transport too");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_GUNSHIP), 0, true, true), R.ST_DCHK_RESEARCH, "and needs its research");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_VTOL), ALL, true, true), R.ST_DCHK_OK, "the VTOL is built at the Helipad");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_VTOL), 0, true, true), R.ST_DCHK_RESEARCH, "after Gunship Armament");
  const heavy = design(R.ST_CH_APC, R.ST_EN_STANDARD, 4, 4, 4, R.ST_WP_GL, R.ST_WP_HMG);
  assert.equal(R.St_DesignWeight(heavy), 21, "16 plates and 2.5 t of guns: 10.5 t");
  assert.equal(R.St_DesignCheck(heavy, ALL, true, false), R.ST_DCHK_WEIGHT, "over the APC's 10 t");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_APC, R.ST_EN_STANDARD, 5, 0, 0), ALL, true, false), R.ST_DCHK_PLATES, "5 on a facing of 4");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_APC, R.ST_EN_STANDARD, -1, 0, 0), ALL, true, false), R.ST_DCHK_PLATES);
  assert.equal(R.St_DesignCheck(design(R.ST_CH_APC, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_CANNON), ALL, true, false), R.ST_DCHK_SLOT, "an L gun in an S slot");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_APC, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_MG, R.ST_WP_MG, R.ST_WP_MG), ALL, true, false), R.ST_DCHK_SLOT, "a third slot it has not");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_ARTY), ALL, true, false), R.ST_DCHK_SLOT, "the artillery gun only on the artillery");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_LCANNON, R.ST_WP_MG), ALL, true, false), R.ST_DCHK_OK, "an M gun in an L slot");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, 9, 1, 0, 0), ALL, true, false), R.ST_DCHK_ENGINE);
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0, 12), ALL, true, false), R.ST_DCHK_WEAPON);
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_FUSION, 1, 0, 0), 1 << 6, true, false), R.ST_DCHK_RESEARCH, "Fusion needs Energy Weapons");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_MISSILE), 1 << 6, true, false), R.ST_DCHK_RESEARCH, "missiles need Anti-Armour Rockets");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0, R.ST_WP_MISSILE), (1 << 6) | (1 << 3), true, false), R.ST_DCHK_OK);
  assert.equal(R.St_DesignCheck(design(R.ST_CH_MEDIUM, R.ST_EN_STANDARD, 1, 0, 0), ALL, false, false), R.ST_DCHK_CUSTOM, "st_veh_custom 0: stock only");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_TANK), ALL, false, true), R.ST_DCHK_OK);
  // the dearest full heavy tank (8.9.7: "about 1,500")
  const dear = design(R.ST_CH_HEAVY, R.ST_EN_PERFORMANCE, 8, 6, 4, R.ST_WP_CANNON, R.ST_WP_MISSILE, R.ST_WP_MG);
  assert.equal(R.St_DesignCost(dear), 1470);
  assert.equal(R.St_DesignWeight(dear), 37, "18.5 t");
  assert.equal(R.St_DesignCheck(dear, ALL, true, false), R.ST_DCHK_OK, "within the heavy chassis's 24 t");
});

test("the plates' kinds and the smoke (8.9.11): weight, cost, armour, research, and which chassis takes them", () => {
  const d = stock(R.ST_STOCK_TANK);
  d[R.ST_DES_ARMOUR] = R.ST_ARM_REACTIVE;
  d[R.ST_DES_DEFENCE] = R.ST_DEF_SMOKE;
  assert.equal(R.St_DesignWeight(d), 24, "9 plates at 0.75 t, 0.25 t over counted as a half, the weapons 4.5 t, the smoke 0.5 t");
  assert.equal(R.St_DesignCost(d), 826 + 90 + 60);
  assert.equal(R.St_DesignArmour(d, 0), 600);
  assert.equal(R.St_DesignCheck(d, ALL, true, false), R.ST_DCHK_OK);
  assert.equal(R.St_DesignCheck(d, 1 << 6, true, false), R.ST_DCHK_RESEARCH);
  assert.equal(R.St_DesignCheck(d, (1 << 6) | (1 << 16), true, false), R.ST_DCHK_RESEARCH, "the smoke's own research");
  assert.equal(R.St_DesignCheck(d, (1 << 6) | (1 << 16) | (1 << 15), true, false), R.ST_DCHK_OK);
  assert.equal(R.St_DesignCheck(d, ALL, false, false), R.ST_DCHK_CUSTOM);
  d[R.ST_DES_ARMOUR] = R.ST_ARM_CAGE;
  assert.equal(R.St_DesignWeight(d), 15);
  assert.equal(R.St_DesignCost(d), 826 - 18 + 60);
  assert.equal(R.St_DesignArmour(d, 0), 300, "a cage has half the points");
  d[R.ST_DES_ARMOUR] = 3;
  assert.equal(R.St_DesignCheck(d, ALL, true, false), R.ST_DCHK_PART);
  assert.equal(R.St_ChassisDefence(R.ST_CH_TRANSPORT), false, "a helicopter has its flares");
  const w = stock(R.ST_STOCK_WALKER);
  w[R.ST_DES_ARMOUR] = R.ST_ARM_CAGE;
  assert.equal(R.St_DesignCheck(w, ALL, true, false), R.ST_DCHK_PART);
});

test("build time (8.9.1): the chassis's, plus st_veh_build_slot a filled slot", () => {
  assert.equal(R.St_DesignBuildSecs(stock(R.ST_STOCK_TANK), 3), 46);
  assert.equal(R.St_DesignBuildSecs(stock(R.ST_STOCK_APC), 3), 28);
  assert.equal(R.St_DesignBuildSecs(design(R.ST_CH_APC, R.ST_EN_STANDARD, 0, 0, 0), 3), 25);
  assert.equal(R.St_BuildLeft(10000, 10000, 28), 28);
  assert.equal(R.St_BuildLeft(37500, 10000, 28), 1, "half a second left reads as one");
  assert.equal(R.St_BuildLeft(38000, 10000, 28), 0);
  assert.equal(R.St_BuildPct(24000, 10000, 28), 50);
  assert.equal(R.St_BuildPct(5000, 10000, 28), 0);
  assert.equal(R.St_BuildPct(99000, 10000, 28), 100);
});

test("caps (8.1, 8.9.1): each chassis's own, four tanks in all (two heavy), the side's overall cap", () => {
  assert.equal(R.St_VehOverallCap(12, 4, 0), 12);
  assert.equal(R.St_VehOverallCap(12, 4, 2), 20, "two tiers of players");
  assert.equal(R.St_VehOverallCap(12, 4, -1), 12);
  // chassis, its own count, the tanks in all, every vehicle, the overall cap
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 1, 0, 1, 12), true);
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 2, 0, 2, 12), false, "two APCs");
  assert.equal(R.St_VehCapOk(R.ST_CH_MEDIUM, 2, 3, 5, 12), true);
  assert.equal(R.St_VehCapOk(R.ST_CH_LIGHT, 0, 4, 5, 12), false, "four tanks in all already");
  assert.equal(R.St_VehCapOk(R.ST_CH_HEAVY, 2, 2, 4, 12), false, "two heavy tanks");
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 0, 0, 12, 12), false, "the side's 12");
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 0, 0, 12, 0), true, "no overall cap");
  assert.equal(R.St_VehOverallCap(0, 4, 2), 0, "st_veh_max 0 is off, whatever the players add");
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 2, 0, 2, 12, 3), true, "st_veh_max_apc 3 replaces the game's two");
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 1, 0, 1, 12, 1), false, "st_veh_max_apc 1 lowers it");
  assert.equal(R.St_VehCapOk(R.ST_CH_APC, 9, 0, 9, 12, -1), true, "-1: no cap of the type");
  assert.equal(R.St_VehCapOk(R.ST_CH_LIGHT, 0, 4, 5, 12, 0, 0), true, "st_veh_max_tanks 0: no tank cap");
  assert.equal(R.St_VehCapOk(R.ST_CH_LIGHT, 0, 4, 5, 12, 0, 6), true);
});

test("the queue (8.2): one on the line and st_veh_queue waiting", () => {
  assert.equal(R.St_QueueRoom(0, 3), true);
  assert.equal(R.St_QueueRoom(3, 3), true, "the one being built and two waiting: room for a third");
  assert.equal(R.St_QueueRoom(4, 3), false);
  assert.equal(R.St_QueueRoom(47, 0), true, "st_veh_queue 0: no limit");
  assert.equal(R.St_QueueRoom(1, 1), true);
});

const cells = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
test("which vehicles a map offers (st_veh_allow): stock keys in any case, split by space, comma or semicolon; empty or all offers every chassis", () => {
  const A = (list, c) => R.St_VehListAllows(cells(list), c);
  for (const c of [R.ST_CH_BUGGY, R.ST_CH_APC, R.ST_CH_LIGHT, R.ST_CH_MEDIUM, R.ST_CH_HEAVY, R.ST_CH_ARTILLERY, R.ST_CH_WALKER, R.ST_CH_TRANSPORT, R.ST_CH_GUNSHIP, R.ST_CH_VTOL]) {
    assert.equal(A("", c), true, "an empty list offers all");
    assert.equal(A("   ", c), true, "so does one of blanks");
    assert.equal(A("all", c), true);
    assert.equal(A("buggy ALL", c), true, "all anywhere in it, any case");
  }
  assert.equal(A("buggy apc artillery", R.ST_CH_BUGGY), true);
  assert.equal(A("buggy apc artillery", R.ST_CH_ARTILLERY), true);
  assert.equal(A("buggy apc artillery", R.ST_CH_MEDIUM), false, "a tank is not on that map");
  assert.equal(A("Buggy,APC;Artillery", R.ST_CH_APC), true, "separators and case");
  assert.equal(A("tank", R.ST_CH_MEDIUM), true, "tank is the medium chassis");
  assert.equal(A("medium", R.ST_CH_MEDIUM), true);
  assert.equal(A("tank", R.ST_CH_LIGHT), false, "light is its own key");
  assert.equal(A("light heavy", R.ST_CH_HEAVY), true);
  assert.equal(A("arty mech heli", R.ST_CH_ARTILLERY), true, "the short names");
  assert.equal(A("arty mech heli", R.ST_CH_WALKER), true);
  assert.equal(A("arty mech heli", R.ST_CH_TRANSPORT), true);
  assert.equal(A("gunship", R.ST_CH_GUNSHIP), true);
  assert.equal(A("gunship", R.ST_CH_TRANSPORT), false);
  assert.equal(A("gunship", R.ST_CH_VTOL), false, "the VTOL has its own word");
  assert.equal(A("vtol", R.ST_CH_VTOL), true);
  assert.equal(A("nonsense", R.ST_CH_BUGGY), false, "a list of words that are no key offers nothing");
  assert.equal(A("nonsense buggy", R.ST_CH_BUGGY), true, "an unknown word does not spoil the others");
  assert.equal(A("walkers", R.ST_CH_WALKER), false, "keys are whole words");
  assert.equal(A("buggyapc", R.ST_CH_BUGGY), false);
  assert.equal(R.St_VehKeyChassis(cells("apc")), R.ST_CH_APC);
  assert.equal(R.St_VehKeyChassis(cells("zzz")), 0);
  assert.equal(A("tank" + " ".repeat(40) + "buggy", R.ST_CH_BUGGY), true, "long gaps do not matter");
  assert.equal(A("averyveryverylongunknownwordhere buggy", R.ST_CH_BUGGY), true, "a long word is cut, not overrun");
});

test("open buying (st_factory_who 0): at the factory, under the per-player cap, after the cooldown", () => {
  assert.equal(R.St_OpenBuyWhy(100, 400, 0, 1, 0), R.ST_OPEN_OK);
  assert.equal(R.St_OpenBuyWhy(400, 400, 0, 1, 0), R.ST_OPEN_OK, "at the edge of the reach");
  assert.equal(R.St_OpenBuyWhy(401, 400, 0, 1, 0), R.ST_OPEN_FAR);
  assert.equal(R.St_OpenBuyWhy(-1, 400, 0, 1, 0), R.ST_OPEN_FAR, "no finished factory");
  assert.equal(R.St_OpenBuyWhy(0, 400, 1, 1, 0), R.ST_OPEN_MANY, "st_factory_per_player 1");
  assert.equal(R.St_OpenBuyWhy(0, 400, 1, 2, 0), R.ST_OPEN_OK);
  assert.equal(R.St_OpenBuyWhy(0, 400, 9, 0, 0), R.ST_OPEN_OK, "st_factory_per_player 0: no limit");
  assert.equal(R.St_OpenBuyWhy(9000, 0, 0, 1, 0), R.ST_OPEN_OK, "st_factory_reach 0: anywhere");
  assert.equal(R.St_OpenBuyWhy(-1, 0, 0, 1, 0), R.ST_OPEN_FAR, "a side with no factory is refused even then");
  assert.equal(R.St_OpenBuyWhy(0, 400, 0, 1, 12), R.ST_OPEN_SOON, "the cooldown");
  assert.equal(R.St_OpenBuyWhy(0, 400, 0, 1, 0), R.ST_OPEN_OK);
});

test("open buying's approvals: custom designs and refits ask the commander unless their cvar is 0", () => {
  assert.equal(R.St_OpenNeedsApproval(false, false, 1, 1), false, "a library design never does");
  assert.equal(R.St_OpenNeedsApproval(true, false, 1, 1), true);
  assert.equal(R.St_OpenNeedsApproval(true, false, 0, 1), false, "st_factory_custom_approve 0");
  assert.equal(R.St_OpenNeedsApproval(false, true, 1, 1), true);
  assert.equal(R.St_OpenNeedsApproval(false, true, 1, 0), false, "st_factory_refit_approve 0");
  assert.equal(R.St_OpenNeedsApproval(true, true, 1, 0), true, "a refit to a custom design needs both off");
  assert.equal(R.St_OpenNeedsApproval(true, true, 0, 0), false);
});

test("requests (8.2, 8.9.8): one waiting a player, a design that passes, a factory; the reservation lapses", () => {
  assert.equal(R.St_RequestWhy(false, true, 0, 1, R.ST_DCHK_OK), R.ST_REQ_OK);
  assert.equal(R.St_RequestWhy(false, true, 1, 1, R.ST_DCHK_OK), R.ST_REQ_WAITING, "st_veh_request_max 1");
  assert.equal(R.St_RequestWhy(false, true, 1, 2, R.ST_DCHK_OK), R.ST_REQ_OK);
  assert.equal(R.St_RequestWhy(false, true, 9, 0, R.ST_DCHK_OK), R.ST_REQ_OK, "st_veh_request_max 0: no limit");
  assert.equal(R.St_RequestWhy(false, true, 0, 1, R.ST_DCHK_WEIGHT), R.ST_REQ_DESIGN);
  assert.equal(R.St_RequestWhy(false, false, 0, 1, R.ST_DCHK_OK), R.ST_REQ_NOFACTORY);
  assert.equal(R.St_RequestWhy(true, true, 0, 1, R.ST_DCHK_OK), R.ST_REQ_COMMANDER, "the commander orders");
  assert.equal(R.St_RequestLives(true, 1, 1, 10, 120), true);
  assert.equal(R.St_RequestLives(true, 1, 2, 10, 120), false, "he changed sides");
  assert.equal(R.St_RequestLives(false, 1, 1, 10, 120), false, "he left");
  assert.equal(R.St_RequestLives(true, 1, 1, 120, 120), false, "too old");
  assert.equal(R.St_RequestLives(true, 1, 1, 9999, 0), true, "no age limit");
  // the reservation: st_veh_reserve 30 s for the requester
  assert.equal(R.St_ReserveAllows(5, 5, 1000, 31000), true, "the requester");
  assert.equal(R.St_ReserveAllows(5, 6, 1000, 31000), false, "anyone else waits");
  assert.equal(R.St_ReserveAllows(5, 6, 31000, 31000), true, "until it lapses");
  assert.equal(R.St_ReserveAllows(0, 6, 0, 0), true, "nobody's");
});

test("refits (8.9.9): the difference, approval only for a dearer one, half back for a cheaper one, time by changed parts", () => {
  const tank = stock(R.ST_STOCK_TANK), light = stock(R.ST_STOCK_LIGHT);
  const up = design(R.ST_CH_MEDIUM, R.ST_EN_PERFORMANCE, 6, 2, 1, R.ST_WP_CANNON, R.ST_WP_MG);
  assert.equal(R.St_DesignCost(up), 826 + 114 + 20);
  assert.equal(R.St_RefitPrice(R.St_DesignCost(up), R.St_DesignCost(tank)), 134);
  assert.equal(R.St_RefitNeedsApproval(R.St_DesignCost(up), R.St_DesignCost(tank)), true);
  assert.equal(R.St_RefitNeedsApproval(R.St_DesignCost(tank), R.St_DesignCost(up)), false);
  assert.equal(R.St_RefitPrice(R.St_DesignCost(tank), R.St_DesignCost(up)), 0);
  assert.equal(R.St_RefitRefund(R.St_DesignCost(tank), R.St_DesignCost(up), 50), 67, "st_refit_refund 0.5 of 134");
  assert.equal(R.St_RefitRefund(R.St_DesignCost(up), R.St_DesignCost(tank), 50), 0);
  assert.equal(R.St_DesignChanges(tank, up), 2, "the engine and the front");
  assert.equal(R.St_RefitSecs(R.St_DesignChanges(tank, up), 10, 2), 14);
  const painted = [...tank];
  painted[R.ST_DES_LOOK] = 3;
  assert.equal(R.St_DesignSame(tank, painted), true, "a look makes no other design");
  assert.equal(R.St_DesignChanges(tank, painted), 0);
  assert.equal(R.St_RefitAllowed(tank, painted), true, "a look alone may be fitted");
  assert.equal(R.St_RefitAllowed(tank, [...tank]), false);
  const odd = [...tank];
  odd[R.ST_DES_ARMOUR] = 1;
  assert.equal(R.St_DesignCheck(odd, 0x3fff, true, false), R.ST_DCHK_RESEARCH, "the reactive plates' research");
  assert.equal(R.St_RefitAllowed(tank, up), true);
  assert.equal(R.St_RefitAllowed(tank, light), false, "another chassis");
  assert.equal(R.St_RefitAllowed(tank, tank), false, "the same design");
});

test("the command truck (8.8): the commander deploys it stopped, on level ground, away from the enemy; deployed it is the HQ and holds still", () => {
  // commander, state, speed, normal (thousandths), least (cos 15 = 966), nearest enemy building, st_truck_enemy_gap, in an enemy zone
  const ok = (over = {}) => {
    const a = { c: true, s: R.ST_TRUCK_DRIVING, v: 0, n: 1000, l: 966, e: -1, g: 2500, z: false, ...over };
    return R.St_TruckDeployWhy(a.c, a.s, a.v, a.n, a.l, a.e, a.g, a.z);
  };
  assert.equal(ok(), R.ST_TDEP_OK);
  assert.equal(ok({ c: false }), R.ST_TDEP_COMMANDER);
  assert.equal(ok({ s: R.ST_TRUCK_DEPLOYED }), R.ST_TDEP_BUSY);
  assert.equal(ok({ s: R.ST_TRUCK_UNDEPLOYING }), R.ST_TDEP_BUSY);
  assert.equal(ok({ v: 150 }), R.ST_TDEP_MOVING);
  assert.equal(ok({ v: -150 }), R.ST_TDEP_MOVING, "backing up");
  assert.equal(ok({ v: 15 }), R.ST_TDEP_OK, "a crawl is stopped");
  assert.equal(ok({ n: 940 }), R.ST_TDEP_SLOPE, "about 20 degrees");
  assert.equal(ok({ e: 2000 }), R.ST_TDEP_ENEMY);
  assert.equal(ok({ e: 3000 }), R.ST_TDEP_OK);
  assert.equal(ok({ z: true }), R.ST_TDEP_ENEMYZONE);
  assert.equal(R.St_TruckUndeployWhy(true, R.ST_TRUCK_DEPLOYED), R.ST_TDEP_OK);
  assert.equal(R.St_TruckUndeployWhy(true, R.ST_TRUCK_DRIVING), R.ST_TDEP_BUSY);
  assert.equal(R.St_TruckUndeployWhy(false, R.ST_TRUCK_DEPLOYED), R.ST_TDEP_COMMANDER);
  // where from (the owner's rule): aboard, or within st_truck_deploy_reach of its box; 0 lifts it
  assert.equal(R.St_TruckReachWhy(true, 5000, 300), R.ST_TDEP_OK, "the driver deploys from inside");
  assert.equal(R.St_TruckReachWhy(false, 300, 300), R.ST_TDEP_OK, "at the edge of the reach");
  assert.equal(R.St_TruckReachWhy(false, 301, 300), R.ST_TDEP_FAR, "from across the base");
  assert.equal(R.St_TruckReachWhy(false, 9000, 0), R.ST_TDEP_OK, "st_truck_deploy_reach 0: from anywhere");
  assert.equal(R.ST_TDEP_COUNT, 8);
  // the clock: st_truck_deploy seconds each way
  assert.equal(R.St_TruckStep(R.ST_TRUCK_DEPLOYING, 9999, 10000), R.ST_TRUCK_DEPLOYING);
  assert.equal(R.St_TruckStep(R.ST_TRUCK_DEPLOYING, 10000, 10000), R.ST_TRUCK_DEPLOYED);
  assert.equal(R.St_TruckStep(R.ST_TRUCK_UNDEPLOYING, 10000, 10000), R.ST_TRUCK_DRIVING);
  assert.equal(R.St_TruckStep(R.ST_TRUCK_DEPLOYED, 99999, 0), R.ST_TRUCK_DEPLOYED, "nothing to change");
  assert.equal(R.St_TruckHQ(R.ST_TRUCK_DEPLOYED), true);
  for (const s of [R.ST_TRUCK_DRIVING, R.ST_TRUCK_DEPLOYING, R.ST_TRUCK_UNDEPLOYING]) assert.equal(R.St_TruckHQ(s), false);
  assert.equal(R.St_TruckMoves(R.ST_TRUCK_DRIVING), true);
  for (const s of [R.ST_TRUCK_DEPLOYED, R.ST_TRUCK_DEPLOYING, R.ST_TRUCK_UNDEPLOYING]) assert.equal(R.St_TruckMoves(s), false);
  assert.equal(R.St_TruckDriver(7), 7, "only the commander drives");
  assert.equal(R.St_TruckDriver(0), -1, "an empty chair: nobody");
});

test("seats for the AI (8.10.7): passengers first, then the gunner, then a gun of his own; never the driver this pass", () => {
  const T = R.ST_FVEH_TANK, A = R.ST_FVEH_APC, K = R.ST_FVEH_TRUCK;
  assert.equal(R.St_VehSeats(T), 3);
  assert.equal(R.St_VehSeats(A), 8);
  assert.equal(R.St_VehSeats(K), 4);
  assert.equal(R.St_VehSeatRole(T, 3), R.ST_ROLE_GUN);
  assert.equal(R.St_VehSeatRole(A, 3), R.ST_ROLE_PASSENGER);
  assert.equal(R.St_VehSeatRole(A, 9), R.ST_ROLE_NONE);
  assert.equal(R.St_AiSeat(A, 0, 0, false), 3, "the APC's first passenger seat");
  assert.equal(R.St_AiSeat(A, 0b11111100, 0, false), 2, "every passenger seat taken: the gunner's");
  assert.equal(R.St_AiSeat(A, 0b11111110, 0, false), 0, "only the driver's left");
  assert.equal(R.St_AiSeat(A, 0b11111110, 0, true), 1);
  assert.equal(R.St_AiSeat(T, 0, 0, false), 2, "the tank: the gunner first");
  assert.equal(R.St_AiSeat(T, 0b010, 0, false), 3, "then the commander's MG");
  assert.equal(R.St_AiSeat(K, 0b0100, 0b1000, false), 2, "the truck's passenger seats taken and held: its ring MG");
  const B = R.ST_FVEH_BUGGY;
  assert.equal(R.St_VehSeats(B), 3, "the buggy: a driver, a gunner and a man beside the driver");
  assert.equal(R.St_VehSeatRole(B, 2), R.ST_ROLE_GUNNER);
  assert.equal(R.St_VehSeatRole(B, 3), R.ST_ROLE_PASSENGER);
  assert.equal(R.St_AiSeat(B, 0, 0, false), 2, "the buggy: the gunner's seat first");
  assert.equal(R.St_AiSeat(B, 0b010, 0, false), 3, "then the one beside the driver");
  assert.equal(R.St_AiSeat(B, 0b110, 0, false), 0, "then only the driver's");
});

test("the chassis a vehicle exists for, and the reTS type each is built as", () => {
  assert.equal(R.St_ChassisType(R.ST_CH_BUGGY), R.ST_FVEH_BUGGY);
  assert.equal(R.St_ChassisType(R.ST_CH_APC), R.ST_FVEH_APC);
  for (const c of [R.ST_CH_LIGHT, R.ST_CH_MEDIUM, R.ST_CH_HEAVY]) assert.equal(R.St_ChassisType(c), R.ST_FVEH_TANK);
  assert.equal(R.St_ChassisType(R.ST_CH_TRANSPORT), R.ST_FVEH_HELI);
  assert.equal(R.St_ChassisType(R.ST_CH_GUNSHIP), R.ST_FVEH_GUNSHIP);
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_BUGGY), ALL, true, true), 0, "the stock Buggy can be built");
  assert.equal(R.St_ChassisType(R.ST_CH_ARTILLERY), R.ST_FVEH_ARTY);
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_ARTILLERY), ALL, true, true), 0, "the stock Artillery can be built");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_ARTILLERY), 0, true, true), R.ST_DCHK_RESEARCH, "after Ballistics");
  assert.equal(R.St_VehSeats(R.ST_FVEH_ARTY), 2);
  assert.equal(R.St_AiSeat(R.ST_FVEH_ARTY, 0, 0, false), 2, "the artillery: the AI takes its gunner's seat");
  // the Mech walker (8.5): st_mech's, its stock design alone, after Walker Program
  assert.equal(R.St_ChassisType(R.ST_CH_WALKER), R.ST_FVEH_WALKER);
  assert.equal(R.St_VehSeats(R.ST_FVEH_WALKER), 1, "the pilot alone");
  assert.equal(R.St_AiSeat(R.ST_FVEH_WALKER, 0, 0, false), 0, "no AI pilots it this pass");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_WALKER), ALL, true, true), R.ST_DCHK_OK, "the stock Walker can be built");
  assert.equal(R.St_DesignCheck(stock(R.ST_STOCK_WALKER), 0, true, true), R.ST_DCHK_RESEARCH, "after Walker Program");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_WALKER, R.ST_EN_STANDARD, 1, 0, 0), ALL, true, false), R.ST_DCHK_SLOT, "no plates on a walker");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_WALKER, R.ST_EN_PERFORMANCE, 0, 0, 0), ALL, true, false), R.ST_DCHK_SLOT, "nor another engine");
  assert.equal(R.St_DesignCheck(design(R.ST_CH_WALKER, R.ST_EN_STANDARD, 0, 0, 0, R.ST_WP_MG), ALL, true, false), R.ST_DCHK_SLOT, "nor a weapon of the parts");
});

test("the gunship's seats (8.16): pilot, chin gunner, two door guns, two who ride", () => {
  const G = R.ST_FVEH_GUNSHIP;
  assert.equal(R.St_VehSeats(G), 6);
  assert.deepEqual([1, 2, 3, 4, 5, 6].map((s) => R.St_VehSeatRole(G, s)),
    [R.ST_ROLE_DRIVER, R.ST_ROLE_GUNNER, R.ST_ROLE_GUN, R.ST_ROLE_GUN, R.ST_ROLE_PASSENGER, R.ST_ROLE_PASSENGER]);
  assert.deepEqual([0, 0b10, 0b110, 0b1110, 0b11110].map((t) => R.St_AiSeat(G, t, 0, false)), [2, 3, 4, 5, 6], "the AI takes the guns first, then it rides");
  assert.equal(R.St_AiSeat(G, 0b111110, 0, false), 0, "never the pilot's");
});

test("the VTOL gunship (8.11.9): it flies, one a side, a pilot and a gunner", () => {
  const V = R.ST_FVEH_VTOL;
  assert.equal(R.St_ChassisType(R.ST_CH_VTOL), V);
  assert.equal(R.St_TypeFlies(V), true);
  assert.equal(R.St_ChassisCap(R.ST_CH_VTOL), 1);
  assert.equal(R.St_VehSeats(V), 2);
  assert.deepEqual([1, 2].map((s) => R.St_VehSeatRole(V, s)), [R.ST_ROLE_DRIVER, R.ST_ROLE_GUNNER]);
  assert.equal(R.St_AiSeat(V, 0, 0, false), 2, "the AI takes the gun");
  assert.equal(R.St_AiSeat(V, 0b10, 0, false), 0, "never the pilot's seat");
  assert.ok(R.St_ChassisTop(R.ST_CH_VTOL) > R.St_ChassisTop(R.ST_CH_GUNSHIP), "faster than the gunship");
  assert.ok(R.St_ChassisHull(R.ST_CH_VTOL) < R.St_ChassisHull(R.ST_CH_GUNSHIP), "with less hull");
});

test("the helicopter's seats (8.11): pilot, co-pilot who rides, two door guns, two who ride; the AI takes the guns first", () => {
  const H = R.ST_FVEH_HELI;
  assert.equal(R.St_VehSeats(H), 6);
  assert.deepEqual([1, 2, 3, 4, 5, 6].map((s) => R.St_VehSeatRole(H, s)),
    [R.ST_ROLE_DRIVER, R.ST_ROLE_PASSENGER, R.ST_ROLE_GUN, R.ST_ROLE_GUN, R.ST_ROLE_PASSENGER, R.ST_ROLE_PASSENGER]);
  assert.deepEqual([0, 0b100, 0b1100, 0b1110, 0b11110].map((t) => R.St_AiSeat(H, t, 0, false)), [3, 4, 2, 5, 6]);
  assert.equal(R.St_AiSeat(H, 0b111110, 0, false), 0, "never the pilot's");
  assert.equal(R.St_AiSeat(H, 0b111110, 0, true), 1);
});

test("the supply truck's seats: a driver and a man beside him, no gun", () => {
  const S = R.ST_FVEH_SUPPLY;
  assert.equal(R.St_VehSeats(S), 2);
  assert.equal(R.St_VehSeatRole(S, 2), R.ST_ROLE_PASSENGER);
});

test("the research mask", () => {
  assert.equal(R.St_HasResearch(0, 0), true, "item 0 always");
  assert.equal(R.St_HasResearch(1 << 13, 13), true);
  assert.equal(R.St_HasResearch(1 << 12, 13), false);
});

test("the AI's fittings: what for", () => {
  const f = R.St_FitFor;   // how many it has, armour, aircraft, men on foot
  assert.equal(f(0, 0, 0, 0), R.ST_FIT_STOCK);
  assert.deepEqual([0, 1, 2].map((h) => f(h, 3, 1, 20)), Array(3).fill(R.ST_FIT_TANKS), "tanks come first, every time");
  assert.equal(f(0, 1, 0, 4), R.ST_FIT_TANKS);
  assert.deepEqual([0, 1].map((h) => f(h, 1, 0, 12)), [R.ST_FIT_MEN, R.ST_FIT_STOCK], "one tank among many men");
  assert.deepEqual([0, 1].map((h) => f(h, 0, 1, 12)), [R.ST_FIT_MEN, R.ST_FIT_AIR]);
});

test("the AI's fittings: smoke launchers", () => {
  const all = (1 << 6) | (1 << 7) | (1 << 13), with_ = all | (1 << R.ST_FRES_SMOKE), of = (n) => { const d = Array(R.ST_DES_CELLS).fill(0); R.St_StockDesign(n, d); return d; };
  let took = 0;
  for (let n = 1; n <= R.ST_STOCKS; n++) {
    const d = of(n), was = of(n);
    assert.equal(!!R.St_FitSmoke(d, all), false, "not before the research");
    if (!R.St_FitSmoke(d, with_)) { assert.ok(R.St_DesignSame(was, d)); continue; }
    took++;
    assert.equal(R.St_DesignCost(d), R.St_DesignCost(was) + 60);
    assert.equal(!!R.St_FitSmoke(d, with_), false, "one is enough");
    assert.equal(R.St_DesignCheck(d, with_, true, false), R.ST_DCHK_OK, `design ${n} with smoke`);
  }
  assert.ok(took >= 4, "APC, tanks, artillery");
  for (const n of [R.ST_STOCK_BUGGY, R.ST_STOCK_ARTILLERY + 1]) assert.equal(!!R.St_FitSmoke(of(n), with_), false);
});

test("the AI's fittings: every one can be built with what the side has researched, and does its work", () => {
  const base = (1 << 6) | (1 << 7) | (1 << 13), FITS = [R.ST_FIT_TANKS, R.ST_FIT_AIR, R.ST_FIT_MEN];
  for (const mask of [base, base | (1 << R.ST_FRES_CAGE), base | (1 << R.ST_FRES_REACTIVE), base | (1 << R.ST_FRES_CAGE) | (1 << R.ST_FRES_REACTIVE)]) {
    for (let n = 1; n <= R.ST_STOCKS; n++) for (const fit of FITS) {
      const d = Array(R.ST_DES_CELLS).fill(0), s = Array(R.ST_DES_CELLS).fill(0);
      R.St_StockDesign(n, d); R.St_StockDesign(n, s);
      const changed = R.St_FitDesign(d, fit, mask);
      assert.equal(changed, !R.St_DesignSame(s, d));
      if (n > R.ST_STOCK_ARTILLERY) { assert.equal(changed, false, "aircraft and the walker stay"); continue; }
      assert.equal(R.St_DesignCheck(d, mask, true, false), R.ST_DCHK_OK, `design ${n} fit ${fit}`);
      assert.ok(R.St_DesignCost(d) <= R.St_DesignCost(s) + 250, `design ${n} fit ${fit}: ${R.St_DesignCost(d)} against ${R.St_DesignCost(s)}`);
      assert.ok(R.St_DesignTop(d) >= R.St_DesignTop(s) * 0.8, `design ${n} fit ${fit} is slow`);
      const hot = R.St_DesignOverheat(d);
      assert.ok(hot < 0 || hot >= 10 || hot >= R.St_DesignOverheat(s), `design ${n} fit ${fit} overheats in ${hot}`);
      if (mask === base) for (const at of [0, 1, 2]) assert.ok(R.St_DesignArmour(d, at) >= R.St_DesignArmour(s, at));
    }
  }
});

test("the base's own vehicles: the first at once, the next once it was lost or away long enough, and never past the pool", () => {
  const due = (had, home, gone, wait, first, standing, most) => R.St_FleetDue(had, home, gone, wait, first, standing, most);
  assert.ok(due(false, false, 0, 45, 0, 0, 6)); // play begins
  assert.ok(!due(false, false, 479, 480, 480, 0, 0)); // the aircraft waits for its time
  assert.ok(due(false, false, 480, 480, 480, 0, 0));
  assert.ok(!due(true, true, 999, 45, 0, 1, 6)); // it stands there
  assert.ok(!due(true, false, 44, 45, 0, 1, 6));
  assert.ok(due(true, false, 45, 45, 0, 1, 6));
  assert.ok(!due(true, false, 999, 45, 0, 6, 6)); // six in the field already
  assert.ok(due(true, false, 999, 45, 0, 60, 0)); // no limit
  assert.ok(!due(true, false, 9999, 0, 0, 0, 6)); // once a match
});

test("an abandoned vehicle goes after its time; a quarter of a bought one's price comes back", () => {
  assert.ok(!R.St_VehAbandoned(179, 180));
  assert.ok(R.St_VehAbandoned(180, 180));
  assert.ok(!R.St_VehAbandoned(99999, 0));
  assert.equal(R.St_RecycleRefund(1000, 25), 250);
  assert.equal(R.St_RecycleRefund(0, 25), 0);
  assert.equal(R.St_RecycleRefund(1000, 0), 0);
});

test("a vehicle rolls out along the pad where a wall is right ahead", () => {
  assert.deepEqual([[800, 100, 100], [250, 800, 800], [100, 800, 300], [100, 300, 800], [100, 800, 800], [100, 90, 100]].map((a) => R.St_PadTurn(...a)), [0, 0, 90, -90, 90, 0]);
});

test("buggies kept for people: none without people, a third of the people past three on top, never more than stand there", () => {
  assert.equal(R.St_KeptForPeople(0, 2, 5), 0);
  assert.equal(R.St_KeptForPeople(1, 2, 5), 2);
  assert.equal(R.St_KeptForPeople(3, 2, 5), 2);
  assert.equal(R.St_KeptForPeople(4, 2, 5), 3);
  assert.equal(R.St_KeptForPeople(8, 2, 3), 3);
  assert.equal(R.St_KeptForPeople(2, 0, 3), 0);
});
