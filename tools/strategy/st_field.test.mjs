// STRATEGY's rules of the field without a game: include\st_field.inc itself (taking a zone, placing, building up, repairing,
// damage, razing), turned into JavaScript and run against the cases below.
//
//   node --test tools/strategy/st_field.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_zones.amxx and st_build.amxx are compiled from. st_field.inc says what it may hold for this to work (st_rules.inc's subset,
// plus a division written "(a) / b", which is rounded down here as Pawn rounds it): a stock it cannot turn fails the first test.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_field.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_field.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_field.inc keeps to) into JavaScript: the defines become constants, the stocks functions, "(a) / b" a whole number. */
export function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^const\s+/, "").replace(/^bool:/, "").replace(/\[\]$/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  // Pawn's integer division: only "(a) / b", of numbers the include keeps non-negative
  t = t.replace(/\(([^()]*)\) \/ (\w+)/g, "Math.floor(($1) / $2)");
  if (/[^/*]\/[^/*]/.test(t.replace(/Math\.floor\(\([^()]*\) \/ \w+\)/g, ""))) throw new Error("st_field.inc divides in a form this test cannot turn");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("st_field.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const R = toJs(fs.readFileSync(INC, "latin1"));

test("the include turns into JavaScript, every rule there", () => {
  for (const f of ["St_CapMover", "St_CapRate", "St_CapFull", "St_CapStep", "St_CapEvent", "St_CapHeld", "St_CapDone", "St_CapBlock", "St_CapBarring", "St_CapCounts",
    "St_CapPercent", "St_WorkerRate", "St_WorkerCounts", "St_BuildRate", "St_BuildFull", "St_RepairPerSecond", "St_FrameHealthPct", "St_DmgKind", "St_DmgShare",
    "St_DamageStage", "St_StageSkin", "St_Share", "St_RazeRefund", "St_PlaceGround", "St_Clear", "St_PlaceNear", "St_InReach", "St_ForwardZone",
    "St_PlaceRefinery", "St_PlaceLimits", "St_SnapYaw", "St_ResearchRefund", "St_KindBarricade"]) {
    assert.equal(typeof R[f], "function", f);
  }
  assert.equal(R.ST_PLACE_COUNT, 24);
});

// One zone run tick by tick as st_zones runs it (0.25 s ticks); returns the seconds until the event, or -1.
function runZone({ owner, prog, mover, cappers, time = 30, speedup = 50, maxcap = 6, until }) {
  const full = R.St_CapFull(time), rate = R.St_CapRate(cappers, maxcap, speedup);
  let p = prog === "full" ? R.St_CapHeld(owner, full) : prog;
  for (let tick = 1; tick <= 4 * 600; tick++) {
    p = R.St_CapStep(p, mover, rate, 250, full);
    const ev = R.St_CapEvent(owner, mover, p, full);
    if (ev === R.ST_CAP_LOST) { if (until === "lost") return tick / 4; owner = 0; }
    if (ev === R.ST_CAP_TAKEN) return tick / 4;
  }
  return -1;
}

test("taking a zone (12.2): one player 30 s, each more faster, an enemy's twice as long", () => {
  assert.equal(R.St_CapMover(2, 0), 1);
  assert.equal(R.St_CapMover(0, 3), 2);
  assert.equal(R.St_CapMover(0, 0), 0);
  assert.equal(R.St_CapMover(1, 1), -1, "both inside: contested, nothing moves");
  assert.equal(R.St_CapRate(1, 6, 50), 100);
  assert.equal(R.St_CapRate(3, 6, 50), 200, "two more at 0.5 each");
  assert.equal(R.St_CapRate(12, 6, 50), 350, "only st_zone_maxcap count");
  assert.equal(R.St_CapRate(0, 6, 50), 0);
  assert.equal(R.St_CapRate(4, 0, 50), 100, "a maxcap of 0 is read as 1");
  assert.equal(runZone({ owner: 0, prog: 0, mover: 1, cappers: 1 }), 30, "one player takes a neutral zone in st_zone_time");
  assert.equal(runZone({ owner: 0, prog: 0, mover: 2, cappers: 3 }), 15, "three players twice as fast");
  assert.equal(runZone({ owner: 2, prog: "full", mover: 1, cappers: 1, until: "lost" }), 30, "the enemy's is worn to neutral first");
  assert.equal(runZone({ owner: 2, prog: "full", mover: 1, cappers: 1 }), 60, "then taken: twice as long");
  const full = R.St_CapFull(30);
  assert.equal(R.St_CapStep(full - 10, 1, 100, 250, full), full, "never past the end");
  assert.equal(R.St_CapStep(-full + 10, 2, 100, 250, full), -full);
  assert.equal(R.St_CapStep(500, 0, 100, 250, full), 500, "nobody moving keeps the progress");
  assert.equal(R.St_CapDone(1, 1, full, full), true, "held in full: nothing to take");
  assert.equal(R.St_CapDone(1, 1, full - 1, full), false, "worn a little: the holder wins it back");
  assert.equal(R.St_CapDone(2, 2, -full, full), true);
  assert.equal(R.St_CapEvent(1, 1, full, full), R.ST_CAP_NONE, "its own zone is never taken again");
  assert.equal(R.St_CapPercent(full / 2, full), 50);
  assert.deepEqual([0, 24, 25, 60, 75, 99, 100].map(R.St_CapTick), [1, 1, 2, 3, 4, 4, 4], "the tick's four steps");
  assert.equal(R.St_CapPercent(-full, full), 100);
  assert.equal(R.St_CapFull(0), R.St_CapFull(1), "a time under a second is a second");
});

test("what stops a side moving a zone: links, defenders, a base's buildings", () => {
  // owner, mover, links on, linked, defenders, base, enemy buildings standing in it
  assert.equal(R.St_CapBlock(0, 1, true, true, 0, 0), R.ST_CAPB_OK);
  assert.equal(R.St_CapBlock(0, 1, true, false, 0, 0), R.ST_CAPB_LINK, "no zone of the side linked to it");
  assert.equal(R.St_CapBlock(0, 1, false, false, 0, 0), R.ST_CAPB_OK, "st_zone_links 0");
  assert.equal(R.St_CapBlock(0, 1, true, true, 3, 0), R.ST_CAPB_DEFENDED, "neutral, 3 defenders inside");
  assert.equal(R.St_CapBlock(2, 1, true, true, 3, 0), R.ST_CAPB_OK, "a held zone has no defenders to count");
  assert.equal(R.St_CapBlock(2, 1, true, true, 0, 1), R.ST_CAPB_BUILDINGS, "a building of side 2 standing in it");
  assert.equal(R.St_CapBlock(2, 1, true, true, 0, 0), R.ST_CAPB_OK, "everything in it destroyed");
  assert.equal(R.St_CapBlock(1, 1, true, false, 5, 0), R.ST_CAPB_OK, "its own zone it always wins back");
  assert.equal(R.St_CapBlock(1, 1, true, false, 5, 2), R.ST_CAPB_BUILDINGS, "but not with enemy buildings in it");
  // st_zone_buildings 1 and 2: every zone; 0: the enemy's base only
  assert.equal(R.St_CapBarring(1, 0, 1, 0, 3), 3, "a neutral field zone the enemy built in");
  assert.equal(R.St_CapBarring(2, 2, 1, 0, 3), 3);
  assert.equal(R.St_CapBarring(1, 1, 1, 1, 3), 3, "the side's own worn base");
  assert.equal(R.St_CapBarring(0, 2, 1, 0, 3), 0, "the old rule: a field zone is free");
  assert.equal(R.St_CapBarring(0, 2, 1, 2, 3), 3, "the old rule: the enemy's base");
  assert.equal(R.St_CapBarring(0, 1, 1, 1, 3), 0);
  // what counts
  const D = R.ST_BSTATE_DONE;
  for (const k of ["TRUCK", "BARRACKS", "REFINERY", "ARMORY", "TOWER", "LAB", "SENTRY", "FACTORY", "DEPOT", "RADAR"]) {
    assert.equal(R.St_CapCounts(1, R["ST_KIND_" + k], D), true, k);
    assert.equal(R.St_CapCounts(1, R["ST_KIND_" + k], R.ST_BSTATE_FRAME), false, k + "'s frame");
    assert.equal(R.St_CapCounts(1, R["ST_KIND_" + k], R.ST_BSTATE_WRECK), false, k + "'s wreck");
  }
  for (const k of ["SANDBAGS", "BARRIER", "HEDGEHOG", "SCRAPWALL"]) {
    assert.equal(R.St_CapCounts(1, R["ST_KIND_" + k], D), true, k);
    assert.equal(R.St_CapCounts(2, R["ST_KIND_" + k], D), false, k + " with 2");
    assert.equal(R.St_CapCounts(0, R["ST_KIND_" + k], D), false, k + " with 0");
  }
  assert.equal(R.St_CapCounts(1, R.ST_KIND_PAD, D), false, "a transporter pad");
  assert.equal(R.St_CapCounts(1, 0, D), false, "no kind");
});

test("building up a frame (5.2, SETTLED): everyone builds, engineers faster, the fastest st_build_workers stack; alone it builds at st_build_auto", () => {
  assert.equal(R.St_WorkerRate(false, 200, 0), 100, "anyone with the tool or E");
  assert.equal(R.St_WorkerRate(true, 200, 0), 200, "an engineer, st_build_eng_rate 2");
  assert.equal(R.St_WorkerRate(true, 200, 150), 150, "the tool's own speed wins");
  assert.equal(R.St_WorkerCounts(100, 3, 4, 100), true, "room for a fourth");
  assert.equal(R.St_WorkerCounts(100, 4, 4, 100), false, "four already, none slower");
  assert.equal(R.St_WorkerCounts(200, 4, 4, 100), true, "an engineer takes a slower builder's place");
  assert.equal(R.St_BuildRate(400, 4, 25), 400);
  assert.equal(R.St_BuildRate(0, 0, 25), 25, "nobody on it: a quarter");
  assert.equal(R.St_BuildRate(0, 0, 0), 0, "st_build_auto 0: it waits");
  // four ordinary builders finish a 45-second barracks in about 11 seconds, four engineers in about 6
  const full = R.St_BuildFull(45);
  const secs = (rate) => { let w = 0, ticks = 0; while (w < full) { w += R.St_BuildRate(rate, 4, 25) * 100; ticks++; } return Math.ceil(ticks / 10); };
  assert.equal(secs(400), 12, "11.25 s, on 0.1 s ticks");
  assert.equal(secs(800), 6);
  assert.equal(R.St_FrameHealthPct(0, full, 10), 10, "a frame starts at 10%");
  assert.equal(R.St_FrameHealthPct(full / 2, full, 10), 55);
  assert.equal(R.St_FrameHealthPct(full, full, 10), 100);
  assert.equal(R.St_RepairPerSecond(200, 40, false), 80, "two ordinary builders");
  assert.equal(R.St_RepairPerSecond(200, 40, true), 0, "st_repair_pause after a hit");
  assert.equal(R.St_RepairPerSecond(250, 40, false), 100);
});

test("damage (5.3): bullets a tenth, blades nothing, explosions in full, frames half as much again", () => {
  assert.equal(R.St_DmgKind(2 | 8192), R.ST_HIT_BULLET, "a TS bullet: DMG_BULLET | DMG_NEVERGIB");
  assert.equal(R.St_DmgKind(64 | 8192), R.ST_HIT_BLAST, "a grenade");
  assert.equal(R.St_DmgKind(4 | 8192), R.ST_HIT_MELEE, "a blade");
  assert.equal(R.St_DmgKind(128 | 8192), R.ST_HIT_MELEE, "a fist or a thrown knife");
  assert.equal(R.St_DmgKind(0), R.ST_HIT_OTHER);
  assert.equal(R.St_DmgShare(R.ST_HIT_BULLET, 10, false, 150, false), 1000, "an M4A1 round of 30 does 3");
  assert.equal(R.St_DmgShare(R.ST_HIT_BULLET, 10, true, 150, false), 1500, "on a frame");
  assert.equal(R.St_DmgShare(R.ST_HIT_MELEE, 10, false, 150, false), 0);
  assert.equal(R.St_DmgShare(R.ST_HIT_BLAST, 10, false, 150, false), 10000);
  assert.equal(R.St_DmgShare(R.ST_HIT_OTHER, 10, false, 150, false), 10000);
  assert.equal(R.St_DmgShare(R.ST_HIT_BULLET, 10, false, 150, true), 10000, "razor wire takes everything in full");
  assert.equal(R.St_DamageStage(1000, 1000), 0);
  assert.equal(R.St_DamageStage(750, 1000), 1, "at 75%");
  assert.equal(R.St_DamageStage(500, 1000), 2);
  assert.equal(R.St_DamageStage(250, 1000), 3, "a quarter: sparks");
  assert.equal(R.St_StageSkin(0), 0);
  assert.equal(R.St_StageSkin(2), 1);
  assert.equal(R.St_StageSkin(3), 2);
});

test("razing (3.4): a frame 75%, a building 50% unless it is under half, a barricade 50% at once", () => {
  // cost, barricade, finished, hp, maxhp, st_raze_refund, st_raze_refund_frame, st_raze_hurt
  assert.equal(R.St_RazeRefund(350, false, false, 300, 3000, 50, 75, 50), 262, "an unbuilt frame, whatever its health");
  assert.equal(R.St_RazeRefund(350, false, true, 3000, 3000, 50, 75, 50), 175);
  assert.equal(R.St_RazeRefund(350, false, true, 1500, 3000, 50, 75, 50), 175, "exactly half: still refunded");
  assert.equal(R.St_RazeRefund(350, false, true, 1499, 3000, 50, 75, 50), 0, "about to fall: nothing back");
  assert.equal(R.St_RazeRefund(25, true, true, 100, 800, 50, 75, 50), 12, "a barricade, hurt or not");
  assert.equal(R.St_RazeRefund(0, false, true, 3000, 3000, 50, 75, 50), 0, "the free start barracks");
  assert.equal(R.St_Share(350, 25), 87, "st_kill_bounty 0.25 of a barracks");
  assert.equal(R.St_Share(-5, 25), 0);
});

test("placing (3.3): the ground, what is near, the reach, the limits", () => {
  const P = R;
  assert.equal(P.St_PlaceGround(true, true, 1000, 866, 0, 24, false), P.ST_PLACE_OK);
  assert.equal(P.St_PlaceGround(true, false, 1000, 866, 0, 24, false), P.ST_PLACE_NOFLOOR);
  assert.equal(P.St_PlaceGround(true, true, 800, 866, 0, 24, false), P.ST_PLACE_SLOPE, "about 37 degrees");
  assert.equal(P.St_PlaceGround(true, true, 900, 866, 40, 24, false), P.ST_PLACE_UNEVEN);
  assert.equal(P.St_PlaceGround(false, true, 1000, 866, 0, 24, false), P.ST_PLACE_NOROOM);
  assert.equal(P.St_PlaceGround(true, true, 1000, 866, 0, 24, true), P.ST_PLACE_PASSAGE);
  assert.equal(P.St_Clear(-1, 200), true, "nothing there");
  assert.equal(P.St_Clear(200, 200), false, "the gap itself is too near");
  assert.equal(P.St_Clear(201, 200), true);
  // spawn, gap, node, gap, enemy, gap, fixture
  assert.equal(P.St_PlaceNear(500, 192, 900, 256, 3000, 1200, false), P.ST_PLACE_OK);
  assert.equal(P.St_PlaceNear(100, 192, 900, 256, 3000, 1200, false), P.ST_PLACE_SPAWN);
  assert.equal(P.St_PlaceNear(500, 192, 200, 256, 3000, 1200, false), P.ST_PLACE_NODE, "a node can never be walled shut");
  assert.equal(P.St_PlaceNear(500, 192, -1, 256, 3000, 1200, true), P.ST_PLACE_FIXTURE);
  assert.equal(P.St_PlaceNear(500, 192, -1, 256, 1100, 1200, false), P.ST_PLACE_ENEMY);
  // truck, its radius, barracks, its radius, barricade, held zone, barricade reach
  assert.equal(P.St_InReach(3900, 4000, -1, 2500, false, -1, 2000), true, "inside the truck's 4000");
  assert.equal(P.St_InReach(4100, 4000, 2400, 2500, false, -1, 2000), true, "a finished barracks's 2500");
  assert.equal(P.St_InReach(4100, 4000, -1, 2500, false, 500, 2000), false, "a building does not go by a zone");
  assert.equal(P.St_ForwardZone(1, 1, 0), true, "a barracks does with st_barracks_zones: its own zone");
  assert.equal(P.St_ForwardZone(1, 1, 2), false, "not while the enemy takes it");
  assert.equal(P.St_ForwardZone(1, 0, 1), false, "nor before it is taken");
  assert.equal(P.St_InReach(4100, 4000, -1, 2500, true, 500, 2000), true, "a barricade goes by a held zone's 2000");
  assert.equal(P.St_InReach(-1, 4000, -1, 2500, true, -1, 2000), false, "no truck, no barracks, no zone");
});

test("a refinery goes only on a free node of a zone its side holds, or a cleared neutral one nobody takes (4.2, 12.3)", () => {
  // node, side, zone, owner, taker, defenders
  assert.equal(R.St_PlaceRefinery(0, 1, 3, 1, 0, 0), R.ST_PLACE_NONODE, "no free node there");
  assert.equal(R.St_PlaceRefinery(4, 1, 3, 1, 2, 0), R.ST_PLACE_OK, "its own zone, even under attack");
  assert.equal(R.St_PlaceRefinery(4, 1, 3, 2, 0, 0), R.ST_PLACE_ENEMYZONE);
  assert.equal(R.St_PlaceRefinery(4, 1, 3, 0, 0, 2), R.ST_PLACE_DEFENDED, "its defenders still live");
  assert.equal(R.St_PlaceRefinery(4, 1, 3, 0, 2, 0), R.ST_PLACE_TAKING, "being taken");
  assert.equal(R.St_PlaceRefinery(4, 1, 3, 0, 0, 0), R.ST_PLACE_OK, "neutral and cleared");
  assert.equal(R.St_PlaceRefinery(4, 1, 0, 0, 0, 0), R.ST_PLACE_OK, "a node in no zone");
});

test("the limits: frames, caps, barricades, what a building needs (3.3, 5.1, 6.2)", () => {
  // barricade, frames, st_frames_max, count, cap, barricades standing, st_barricade_max, needs met
  assert.equal(R.St_PlaceLimits(false, 3, 4, 1, 4, 0, 60, true), R.ST_PLACE_OK);
  assert.equal(R.St_PlaceLimits(false, 4, 4, 1, 4, 0, 60, true), R.ST_PLACE_FRAMES);
  assert.equal(R.St_PlaceLimits(true, 4, 4, 0, 0, 10, 60, true), R.ST_PLACE_OK, "barricade frames do not count to st_frames_max");
  assert.equal(R.St_PlaceLimits(false, 0, 4, 4, 4, 0, 60, true), R.ST_PLACE_CAP, "four barracks");
  assert.equal(R.St_PlaceLimits(true, 0, 4, 0, 0, 60, 60, true), R.ST_PLACE_CAP, "st_barricade_max");
  assert.equal(R.St_PlaceLimits(false, 0, 4, 0, 3, 0, 60, false), R.ST_PLACE_NEEDS, "an armory without a finished barracks");
  assert.equal(R.St_SnapYaw(7, 15), 0);
  assert.equal(R.St_SnapYaw(8, 15), 15);
  assert.equal(R.St_SnapYaw(-10, 15), 345);
  assert.equal(R.St_SnapYaw(359, 15), 0);
  assert.equal(R.St_SnapYaw(725, 15), 0);
});

test("research cancelled (3.2) and the barricade kinds", () => {
  assert.equal(R.St_ResearchRefund(400, 0, 1000, 100, 50), 400, "before any progress: all of it");
  assert.equal(R.St_ResearchRefund(400, 10, 1000, 100, 50), 200, "after: half");
  assert.equal(R.St_ResearchRefund(400, 1000, 1000, 100, 50), 0, "finished: nothing to cancel");
  for (const k of [R.ST_KIND_SANDBAGS, R.ST_KIND_BARRIER, R.ST_KIND_HEDGEHOG, R.ST_KIND_SCRAPWALL]) assert.equal(R.St_KindBarricade(k), true);
  for (const k of [R.ST_KIND_TRUCK, R.ST_KIND_BARRACKS, R.ST_KIND_TOWER, R.ST_KIND_LAB]) assert.equal(R.St_KindBarricade(k), false);
});
