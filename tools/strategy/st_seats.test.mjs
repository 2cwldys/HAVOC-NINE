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
const F = new Function(js + "\nreturn { St_SeatMayTake, St_SeatsWanted, St_SeatMayCome, St_SeatLetGo };")();

test("the truck's wheel is the commander's; the rest of a bot's seats anybody's", () => {
  assert.ok(F.St_SeatMayTake(true, false, 1, false));
  assert.ok(!F.St_SeatMayTake(true, true, 1, false));
  assert.ok(F.St_SeatMayTake(true, true, 1, true));
  assert.ok(F.St_SeatMayTake(true, true, 2, false));
  assert.ok(!F.St_SeatMayTake(false, false, 2, false));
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
