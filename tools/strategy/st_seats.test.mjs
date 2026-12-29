// The rules of a vehicle's seats among people and bots (include\st_seats.inc, what st_seats.amxx is compiled from).
//
//   node --test tools/strategy/st_seats.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_seats.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^#define (\w+)\s+(\d+)/gm, "const $1 = $2;").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (bool:)?(\w+)\(([^)]*)\)/gm, (m, t, name, args) => `function ${name}(${args.replace(/bool:/g, "")})`).replace(/\bnew /g, "let ");
const F = new Function(js + "\nreturn { St_SeatMayTake, St_SeatBetter, St_SeatGivenUp, St_SeatsWanted, St_SeatMayCome, St_SeatLetGo, St_SeatsEmpty, St_SeatsZone, St_SeatsBoss };")();

test("the truck's wheel is the commander's; the rest of a bot's seats anybody's", () => {
  assert.ok(F.St_SeatMayTake(true, false, 1, false));
  assert.ok(!F.St_SeatMayTake(true, true, 1, false));
  assert.ok(F.St_SeatMayTake(true, true, 1, true));
  assert.ok(F.St_SeatMayTake(true, true, 2, false));
  assert.ok(!F.St_SeatMayTake(false, false, 2, false));
});

test("E: the wheel from a bot, else a bot's gun, else the seat he has; never one no bot holds", () => {
  const APC = [8, 0b10]; // eight seats, the gun is seat 2
  assert.equal(F.St_SeatBetter(APC[0], 3, 0b1, APC[1], true), 1); // a bot drives
  assert.equal(F.St_SeatBetter(APC[0], 3, 0b11, APC[1], true), 1);
  assert.equal(F.St_SeatBetter(APC[0], 3, 0b10, APC[1], true), 2); // a person drives, a bot has the gun
  assert.equal(F.St_SeatBetter(APC[0], 3, 0, APC[1], true), 0); // people everywhere, or free seats: the game gave the best
  assert.equal(F.St_SeatBetter(APC[0], 2, 0b100, APC[1], true), 0); // he has the gun
  assert.equal(F.St_SeatBetter(APC[0], 1, 0b10, APC[1], true), 0); // he drives
  assert.equal(F.St_SeatBetter(APC[0], 2, 0b1, APC[1], false), 0); // the truck's wheel, an aircraft's stick
  assert.equal(F.St_SeatBetter(APC[0], 5, 0b11, APC[1], false), 2);
});

test("a full vehicle gives up a passenger's place, then a gunner's, then the wheel", () => {
  assert.equal(F.St_SeatGivenUp(8, 0b11111111, 0b10, true), 8);
  assert.equal(F.St_SeatGivenUp(8, 0b00001111, 0b10, true), 4);
  assert.equal(F.St_SeatGivenUp(2, 0b11, 0b10, true), 2);
  assert.equal(F.St_SeatGivenUp(2, 0b01, 0b10, true), 1);
  assert.equal(F.St_SeatGivenUp(2, 0b01, 0b10, false), 0);
  assert.equal(F.St_SeatGivenUp(2, 0, 0b10, true), 0); // people sit there
});

test("a call asks for the free seats behind the wheel only", () => {
  assert.equal(F.St_SeatsWanted(3, 0), 2);
  assert.equal(F.St_SeatsWanted(3, 1), 2);
  assert.equal(F.St_SeatsWanted(8, 0b10000011), 5);
  assert.equal(F.St_SeatsWanted(1, 0), 0);
});

test("only an idle bot of the side in reach comes", () => {
  assert.ok(F.St_SeatMayCome(true, true, false, 0, false, 1500, 1500));
  for (const c of [[false, true, false, 0, false, 10], [true, false, false, 0, false, 10], [true, true, true, 0, false, 10],
    [true, true, false, 2, false, 10], [true, true, false, 0, true, 10], [true, true, false, 0, false, 1501]]) {
    assert.ok(!F.St_SeatMayCome(...c, 1500));
  }
});

test("a called bot is let go when the caller leaves, or gives up", () => {
  assert.ok(!F.St_SeatLetGo(false, false, false, 24, false));
  assert.ok(F.St_SeatLetGo(false, false, false, 25, false));
  assert.ok(F.St_SeatLetGo(false, true, true, 1, true));
  assert.ok(!F.St_SeatLetGo(true, true, true, 90, true));
  assert.ok(F.St_SeatLetGo(true, true, false, 5, false));
  assert.ok(!F.St_SeatLetGo(true, false, false, 90, false));
});

test("passengers get out by themselves where it has stood two seconds at a fight, not at home, not where they were told to get in", () => {
  const out = (o = {}) => { const a = { halves: 4, place: true, foes: 0, home: false, kept: false, ...o }; return !!F.St_SeatsEmpty(a.halves, a.place, a.foes, a.home, a.kept); };
  assert.ok(out());
  assert.ok(out({ place: false, foes: 1 }));
  for (const o of [{ halves: 3 }, { place: false }, { home: true }, { kept: true }, { home: true, foes: 5 }]) assert.ok(!out(o), JSON.stringify(o));
  assert.ok(F.St_SeatsZone(2, 1, 1900, 700));
  assert.ok(F.St_SeatsZone(0, 1, 0, 700));
  assert.ok(!F.St_SeatsZone(1, 1, 0, 700));
  assert.ok(!F.St_SeatsZone(2, 1, 1901, 700));
});

test("the passengers' orders are the driver's, or the first person's behind him", () => {
  assert.ok(F.St_SeatsBoss(1, 0b111));
  assert.ok(F.St_SeatsBoss(3, 0b100));
  assert.ok(F.St_SeatsBoss(3, 0b10100));
  assert.ok(!F.St_SeatsBoss(5, 0b10100));
  assert.ok(!F.St_SeatsBoss(0, 0));
});
