// STRATEGY's kits without a game: include\st_kits.inc itself, turned into JavaScript, run against the cases below.
//
//   node --test tools/strategy/st_kits.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_loadout.amxx is compiled from. st_kits.inc says what it may hold for this to work (integers and bools, one table, no
// division, no strings): a stock it cannot turn fails the first test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_kits.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_kits.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_kits.inc keeps to) into JavaScript: the defines become constants, the table an array, the stocks functions. */
export function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock const (\w+)\[\]\s*=\s*\{([\s\S]*?)\};/gm, "const $1 = [$2];");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^const\s+/, "").replace(/^bool:/, "").replace(/\[\]$/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("st_kits.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const K = toJs(fs.readFileSync(INC, "latin1"));
const P = K.ST_SLOT_PRIMARY, S = K.ST_SLOT_SECONDARY, G = K.ST_SLOT_GADGET, A = K.ST_SLOT_ARMOUR;
const ALL = (1 << 15) - 2;   // every research item, 1 to 14
const has = (...items) => items.reduce((m, i) => m | K.St_ResearchBit(i), 0);
const row = (cls, slot, opt) => K.St_KitRow(cls, slot, opt);
const f = (r, col) => K.St_KitField(r, col);

test("the include turns into JavaScript, every rule there", () => {
  for (const name of ["St_KitField", "St_KitClass", "St_KitCount", "St_KitRow", "St_ResearchBit", "St_ResearchHas", "St_KitOpen",
    "St_KitPick", "St_KitBest", "St_KitFromV1", "St_KitBotPick", "St_KitWeapon", "St_ClassOpen", "St_OfficerLimit", "St_KitApplyNow", "St_ApplyKind", "St_NearestSpawn", "St_SpawnDefault"]) {
    assert.equal(typeof K[name], "function", name);
  }
  assert.equal(K.St_Kit.length, K.ST_KIT_ROWS * K.ST_KIT_W, "ST_KIT_ROWS rows of ST_KIT_W numbers");
});

test("every one of the eight classes has every slot, its default always open (10.2)", () => {
  for (let cls = 1; cls <= K.ST_KIT_CLASSES; cls++) {
    for (const slot of [P, S, G, A]) {
      const n = K.St_KitCount(cls, slot);
      assert.ok(n >= 1, `class ${cls} slot ${slot} has an option`);
      assert.ok(n <= K.ST_KIT_MAXOPT, `class ${cls} slot ${slot}: at most ST_KIT_MAXOPT`);
      assert.equal(f(row(cls, slot, 0), K.ST_KF_NEED), 0, `class ${cls} slot ${slot}: the default needs no research`);
      assert.equal(row(cls, slot, n), -1);
    }
  }
  for (let r = 0; r < K.ST_KIT_ROWS; r++) {
    assert.ok(K.St_KitClass(f(r, K.ST_KF_CLASS)), `row ${r}: a kit class`);
    assert.ok(f(r, K.ST_KF_SLOT) >= P && f(r, K.ST_KF_SLOT) <= A, `row ${r}: a slot`);
    assert.ok(f(r, K.ST_KF_NEED) >= 0 && f(r, K.ST_KF_NEED) <= K.ST_RES_COUNT, `row ${r}: a research item`);
    if (f(r, K.ST_KF_SLOT) === A) assert.equal(f(r, K.ST_KF_WPN), 0, `row ${r}: armour gives no weapon`);
    if (f(r, K.ST_KF_SLOT) === P || f(r, K.ST_KF_SLOT) === S) assert.ok(f(r, K.ST_KF_WPN) > 0, `row ${r}: a weapon slot gives one`);
  }
});

test("the Mech is not a class in Strategy (8.5)", () => {
  assert.equal(K.St_KitClass(9), false);
  assert.equal(K.St_KitClass(0), false);
  for (const slot of [P, S, G, A]) assert.equal(K.St_KitCount(9, slot), 0);
});

test("today's class lines are the defaults (ts_matchmode.cfg tsm_class1..8)", () => {
  // class: [primary MSR, primary Ins, clips], secondary, gadget
  assert.equal(K.St_KitWeapon(row(1, P, 0), 1), 54, "Assault: the HR-7 Halcyon for MSR (10.2c)");
  assert.equal(K.St_KitWeapon(row(1, P, 0), 2), 55, "Assault: the KV-7 Ripsaw for the insurgents");
  assert.equal(K.St_KitWeapon(row(2, P, 0), 1), 56, "Engineer: the HR-3 Kestrel");
  assert.equal(K.St_KitWeapon(row(2, P, 0), 2), 57, "Engineer: the KV-3 Jackal for the insurgents");
  assert.equal(K.St_KitWeapon(row(3, P, 0), 1), 60, "Marksman: the HR-11 Meridian");
  assert.equal(K.St_KitWeapon(row(3, P, 0), 2), 61, "Marksman: the KV-50 Vulture for the insurgents");
  assert.equal(K.St_KitWeapon(row(4, P, 0), 1), 58, "Heavy: the HR-9 Monsoon, open from the start");
  assert.equal(K.St_KitWeapon(row(4, P, 0), 2), 59, "Heavy: the KV-12 Mauler for the insurgents");
  assert.equal(K.St_KitWeapon(row(5, P, 0), 1), 63, "Breacher: the S-12 Breaker");
  assert.equal(f(row(5, P, 0), K.ST_KF_CLIPS), 4);
  assert.equal(K.St_KitWeapon(row(6, P, 0), 1), 56, "Medic: the HR-3 Kestrel");
  assert.equal(K.St_KitWeapon(row(6, P, 0), 2), 57, "Medic: the KV-3 Jackal for the insurgents");
  assert.equal(K.St_KitWeapon(row(7, P, 0), 1), 40, "Officer: the laser rifle");
  assert.equal(f(row(7, S, 0), K.ST_KF_WPN2), 34, "Officer: the Katana with the Glock-18");
  assert.equal(K.St_KitWeapon(row(8, P, 0), 1), 15, "Recon: the STEYR-AUG");
  assert.equal(f(row(8, S, 0), K.ST_KF_WPN), 12, "Recon: the Desert Eagle");
  assert.equal(f(row(1, G, 0), K.ST_KF_WPN), 24, "Assault: one frag");
  assert.equal(f(row(1, G, 0), K.ST_KF_CLIPS), 0, "one frag is 24:0");
  assert.equal(f(row(4, A, 0), K.ST_KF_AMOUNT), 50, "Heavy: armour 50 by default");
  assert.equal(f(row(1, A, 0), K.ST_KF_AMOUNT), 0, "the others: none");
});

test("the Engineer keeps his sentry turret as the default gadget (Q3), the ammo pack the other", () => {
  assert.equal(f(row(2, G, 0), K.ST_KF_GADGET), K.ST_GADGET_TURRET);
  assert.equal(f(row(2, G, 1), K.ST_KF_GADGET), K.ST_GADGET_AMMO);
  assert.equal(f(row(2, G, 1), K.ST_KF_AMOUNT), 3, "tsm_eng_clips +3");
  assert.equal(f(row(2, G, 1), K.ST_KF_NEED), 0, "both always open");
});

test("research gates the better kit (7, 10.2)", () => {
  assert.equal(K.St_ResearchHas(0, 0), true, "nothing needed");
  assert.equal(K.St_ResearchHas(0, K.ST_RES_FIELD_ARMOUR), false);
  assert.equal(K.St_ResearchHas(has(1), K.ST_RES_FIELD_ARMOUR), true);
  assert.equal(K.St_ResearchBit(0), 0);
  // Kevlar for every class but the Recon, behind Field Armour; the Heavy's 100
  for (let cls = 1; cls <= 7; cls++) {
    const kev = row(cls, A, 1);
    assert.equal(f(kev, K.ST_KF_NEED), K.ST_RES_FIELD_ARMOUR, `class ${cls}: the armour upgrade needs Field Armour`);
    assert.equal(K.St_KitPick(cls, A, 1, 0), 0, `class ${cls}: no research, no Kevlar`);
    assert.equal(K.St_KitPick(cls, A, 1, has(1)), 1, `class ${cls}: Field Armour opens it`);
  }
  assert.equal(f(row(4, A, 1), K.ST_KF_AMOUNT), 100, "the Heavy's is 100");
  assert.equal(K.St_KitCount(8, A), 1, "the Recon has no Kevlar: the cloak is his armour");
  // what Improved Arms still opens: the Engineer's Benelli, the Marksman's STEYR, the Medic's MP7
  for (const [cls, opt, wpn] of [[2, 2, 4], [3, 1, 15], [6, 1, 19]]) {
    assert.equal(K.St_KitWeapon(row(cls, P, opt), 1), wpn);
    assert.equal(K.St_KitPick(cls, P, opt, 0), 0, `class ${cls}: locked`);
    assert.equal(K.St_KitPick(cls, P, opt, has(2)), opt, `class ${cls}: Improved Arms`);
  }
  const gated = [];
  for (let r = 0; r < K.ST_KIT_ROWS; r++) if (f(r, K.ST_KF_NEED) === 2) gated.push(f(r, K.ST_KF_WPN));
  assert.deepEqual(gated, [4, 15, 19], "and nothing else");
  // the Heavy: the M60 from the start, the red laser MG42 behind Energy Weapons, the launcher behind its own
  assert.equal(K.St_KitWeapon(row(4, P, 1), 1), 42);
  assert.equal(K.St_KitPick(4, P, 1, has(2, 3)), 0, "a wanted MG42 is the M60 until the research");
  assert.equal(K.St_KitPick(4, P, 1, has(11)), 1, "Energy Weapons opens it");
  assert.equal(K.St_KitWeapon(row(4, P, 2), 1), 41, "the Heavy's rocket launcher");
  assert.equal(K.St_KitPick(4, P, 2, has(2)), 0, "not with Improved Arms");
  assert.equal(K.St_KitPick(4, P, 2, has(3)), 2, "with Anti-Armour Rockets");
  assert.equal(K.St_KitPick(1, P, 4, has(2)), 0, "the laser rifle needs Energy Weapons");
  assert.equal(K.St_KitPick(1, P, 4, has(11)), 4);
  assert.equal(f(row(5, G, 1), K.ST_KF_AMOUNT), 3, "three charges");
  assert.equal(K.St_KitPick(5, G, 1, has(4)), 1, "three charges with Demolitions");
  assert.equal(K.St_KitPick(1, G, 1, has(4)), 1, "a second frag with Demolitions");
  assert.equal(f(row(1, G, 1), K.ST_KF_CLIPS), 1, "two frags is 24:1");
});

test("the Assault's rifles and pistols and the Breacher's shotguns, all open from the start", () => {
  const list = (cls, slot, side) => Array.from({ length: K.St_KitCount(cls, slot) }, (_, o) => K.St_KitWeapon(row(cls, slot, o), side));
  assert.deepEqual(list(1, P, 1), [54, 13, 27, 15, 40]);
  assert.deepEqual(list(1, P, 2), [55, 5, 27, 15, 40], "the other side's rifle second, for either side");
  assert.deepEqual(list(1, S, 1), [62, 2, 14, 1, 9, 12, 31, 28]);
  assert.deepEqual(list(5, P, 1), [63, 20, 26, 11]);
  for (const [cls, slot] of [[1, S], [5, P], [5, S]]) {
    for (let o = 0; o < K.St_KitCount(cls, slot); o++) assert.equal(f(row(cls, slot, o), K.ST_KF_NEED), 0);
  }
  for (let o = 0; o < 4; o++) assert.equal(K.St_KitPick(1, P, o, 0), o);
});

test("a v1 kit keeps the weapons it had", () => {
  // but the M4A1 and the M60E3, whose places MSR's own guns have taken
  const old = { 1: [54, 27, 15, 40], 4: [42, 58, 41] };
  for (const cls of [1, 4]) old[cls].forEach((wpn, o) => {
    assert.equal(K.St_KitWeapon(row(cls, P, K.St_KitFromV1(cls, P, o)), 1), wpn, `class ${cls} option ${o}`);
  });
  for (let o = 0; o < 3; o++) {
    assert.equal(K.St_KitFromV1(1, S, o), o);
    assert.equal(K.St_KitFromV1(5, P, o), o);
    assert.equal(K.St_KitFromV1(4, G, o), o);
  }
});

test("bots carry a mix of the open guns, never the launcher, the same gun for the same bot", () => {
  const all = (1 << 21) - 2;
  for (let cls = 1; cls <= K.ST_KIT_CLASSES; cls++) {
    for (const slot of [P, S]) {
      for (const mask of [0, all]) {
        const seen = new Set();
        for (let id = 1; id <= 32; id++) {
          const o = K.St_KitBotPick(cls, slot, id, mask), r = row(cls, slot, o);
          assert.ok(K.St_KitOpen(r, mask), `class ${cls} slot ${slot} open`);
          assert.notEqual(f(r, K.ST_KF_WPN), 41);
          assert.equal(K.St_KitBotPick(cls, slot, id, mask), o);
          seen.add(o);
        }
        let can = 0;
        for (let o = 0; o < K.St_KitCount(cls, slot); o++) if (K.St_KitOpen(row(cls, slot, o), mask) && f(row(cls, slot, o), K.ST_KF_WPN) !== 41) can++;
        assert.equal(seen.size, can, `class ${cls} slot ${slot}: every open gun is carried by someone`);
      }
    }
  }
  assert.deepEqual([1, 2, 3, 4].map((id) => K.St_KitBotPick(4, P, id, 0)), [0, 0, 0, 0], "before the research every Heavy bot has the M60");
});

test("combat shielding: the last gadget of every class, behind its own research, for the slot's default", () => {
  for (let cls = 1; cls <= K.ST_KIT_CLASSES; cls++) {
    const opt = K.St_KitGadgetOpt(cls, K.ST_GADGET_SHIELD), r = row(cls, G, opt);
    assert.equal(opt, K.St_KitCount(cls, G) - 1, `class ${cls}: the last option (kit_count hides it by that)`);
    assert.ok(opt >= 1, `class ${cls}: never the default`);
    assert.equal(f(r, K.ST_KF_NEED), K.ST_RES_SHIELD);
    assert.equal(f(r, K.ST_KF_WPN), 0, "no weapon in the slot");
    assert.equal(K.St_KitPick(cls, G, opt, ALL & ~has(14)), 0, "not without its research");
    assert.equal(K.St_KitPick(cls, G, opt, has(14)), opt);
  }
  assert.equal(K.St_KitGadgetOpt(1, K.ST_GADGET_TURRET), 0, "a gadget the class has not");
});

test("a saved or picked option is checked every time", () => {
  assert.equal(K.St_KitPick(1, P, 99, ALL), 0, "past the end: the default");
  assert.equal(K.St_KitPick(1, P, -1, ALL), 0, "below 0: the default");
  assert.equal(K.St_KitPick(8, A, 1, ALL), 0, "the Recon's Kevlar does not exist");
  assert.equal(K.St_KitPick(9, P, 0, ALL), 0, "the Mech: nothing, the default");
  assert.equal(K.St_KitPick(1, S, 2, 0), 2, "the Five-seveN needs nothing");
  assert.equal(K.St_KitBest(1, A, 0), 0, "the bots' armour: none without research");
  assert.equal(K.St_KitBest(1, A, has(1)), 1, "Kevlar with it");
  assert.equal(K.St_KitBest(8, A, ALL), 0, "the Recon: none ever");
  assert.equal(K.St_KitOpen(-1, ALL), false);
});

test("class caps (10.5)", () => {
  assert.equal(K.St_ClassOpen(0, 30, false), true, "no cap");
  assert.equal(K.St_ClassOpen(-1, 0, false), false, "not played");
  assert.equal(K.St_ClassOpen(-1, 0, true), false, "not played, even for one who had it");
  assert.equal(K.St_ClassOpen(4, 3, false), true);
  assert.equal(K.St_ClassOpen(4, 4, false), false, "full");
  assert.equal(K.St_ClassOpen(4, 4, true), true, "one who plays it keeps it");
  assert.equal(K.St_OfficerLimit(4, 8, 4), 1, "at least one");
  assert.equal(K.St_OfficerLimit(8, 8, 4), 1);
  assert.equal(K.St_OfficerLimit(15, 8, 4), 1);
  assert.equal(K.St_OfficerLimit(16, 8, 4), 2);
  assert.equal(K.St_OfficerLimit(64, 8, 4), 4, "at most four");
  assert.equal(K.St_OfficerLimit(64, 0, 4), -1, "off: the list's own");
});

test("when a changed kit goes on at once (10.1)", () => {
  assert.equal(K.St_KitApplyNow(false, true, true, 0, 5000), false, "never on the dead: at the next spawn");
  assert.equal(K.St_KitApplyNow(true, true, false, 90000, 5000), true, "at an Armory");
  assert.equal(K.St_KitApplyNow(true, false, true, 90000, 5000), true, "in the lobby");
  assert.equal(K.St_KitApplyNow(true, false, false, 4000, 5000), true, "just spawned");
  assert.equal(K.St_KitApplyNow(true, false, false, 6000, 5000), false, "spawned too long ago");
  assert.equal(K.St_KitApplyNow(true, false, false, -1, 5000), false, "never spawned");
});

test("picking a class or kit is never refused; the Armory is how it goes on at once (10.1)", () => {
  const L = K.ST_APPLY_LATER, KIT = K.ST_APPLY_KIT, CLS = K.ST_APPLY_CLASS;
  assert.deepEqual([L, KIT, CLS], [0, 1, 2]);
  // a picked class: saved for the next spawn away from an Armory, put on in place at one
  assert.equal(K.St_ApplyKind(true, false, true, false), L, "picked, away from an Armory: next spawn");
  assert.equal(K.St_ApplyKind(true, false, true, true), L, "picked, just spawned: still the next spawn (class is set at a spawn)");
  assert.equal(K.St_ApplyKind(true, true, true, true), CLS, "picked, at an Armory: now, in place");
  // the kit of the class he plays: St_KitApplyNow decides
  assert.equal(K.St_ApplyKind(true, true, false, true), KIT, "kit, at an Armory");
  assert.equal(K.St_ApplyKind(true, false, false, true), KIT, "kit, just spawned or in the lobby");
  assert.equal(K.St_ApplyKind(true, false, false, false), L, "kit, away from an Armory: next spawn");
  // the dead: always at the respawn, whatever else is true
  for (const armory of [true, false]) for (const pending of [true, false]) for (const kitnow of [true, false]) {
    assert.equal(K.St_ApplyKind(false, armory, pending, kitnow), L, "dead: respawn");
  }
  // the lobby rule is unchanged: St_KitApplyNow feeds kitnow
  assert.equal(K.St_ApplyKind(true, false, false, K.St_KitApplyNow(true, false, true, 90000, 5000)), KIT, "lobby kit");
});

test("the spawn screen's default: the last pick, else nearest the front (11.3)", () => {
  // three points: a barracks far back, a barracks near the front, a radio not usable (no charges)
  const usable = [true, true, false], front = [9000, 2500, 800];
  assert.equal(K.St_SpawnDefault(3, usable, front, -1), 1, "no pick: the usable one nearest the front");
  assert.equal(K.St_SpawnDefault(3, usable, front, 0), 0, "the last pick while it is usable");
  assert.equal(K.St_SpawnDefault(3, usable, front, 2), 1, "the last pick closed: nearest the front");
  assert.equal(K.St_SpawnDefault(3, [true, true, true], front, -1), 2, "the radio once usable");
  assert.equal(K.St_SpawnDefault(2, [true, true], [-1, -1], -1), 0, "no zone to aim at: the first usable");
  assert.equal(K.St_SpawnDefault(2, [false, true], [-1, -1], -1), 1);
  assert.equal(K.St_SpawnDefault(3, [false, false, false], front, 0), -1, "none usable: no barracks, respawn blocked");
  assert.equal(K.St_SpawnDefault(0, [], [], -1), -1, "no points at all");
  assert.equal(K.St_NearestSpawn(3, [true, true, true], [-1, 400, 300]), 2, "an unknown distance is taken last");
});
