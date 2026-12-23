// The side questions (include\st_side.inc). With two sides they must answer as the plain comparisons they replaced did.
//
//   node --test tools/strategy/st_side.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const inc = fs.readFileSync(path.join(ROOT, "src", "include", "st_side.inc"), "latin1").replace(/\r\n/g, "\n");
const rule = (name) => inc.match(new RegExp("stock bool:" + name + "\\(([^)]*)\\)\\s*\\{([\\s\\S]*?)\\n\\}"));
const most = Number(inc.match(/#define ST_SIDES (\d+)/)[1]);
const two = () => 2;   // St_Sides() of a match of two
const js = ["St_IsEnemy", "St_IsSide", "St_IsFoe"].map((n) => `function ${n}(${rule(n)[1]}) {${rule(n)[2]}}`).join("\n");
const [isEnemy, isSide, isFoe] = new Function("St_Sides", js + "\nreturn [St_IsEnemy, St_IsSide, St_IsFoe];")(two);

const next = inc.match(/stock St_NextFoe\(([^)]*)\)\s*\{([\s\S]*?)\n\}/);
const nextFoe = new Function("St_Sides", "St_IsFoe", `return function (${next[1]}) {${next[2].replace(/\bnew /g, "let ")}}`)(two, isFoe);

const ALL = [0, 1, 2, 99];

test("a loop over the enemies runs once, over 3 - side, and not at all for nobody or the neutrals", () => {
  for (const side of ALL) {
    const seen = [];
    for (let foe = nextFoe(side, 0); foe; foe = nextFoe(side, foe)) seen.push(foe);
    assert.deepEqual(seen, side === 1 || side === 2 ? [3 - side] : [], `${side}`);
  }
});

test("four can fight at the most, and two unless st_sides_play says more", () => {
  assert.equal(most, 4);
  assert.match(inc, /return cv \? clamp\(get_pcvar_num\(cv\), 2, ST_SIDES_MAX\) : 2;/);
});

test("St_IsSide answers as side == 1 || side == 2, and its no as side != 1 && side != 2 and side < 1 || side > 2", () => {
  for (const s of ALL) {
    assert.equal(isSide(s), s === 1 || s === 2, `${s}`);
    assert.equal(!isSide(s), s !== 1 && s !== 2, `${s}`);
    assert.equal(!isSide(s), s < 1 || s > 2, `${s}`);
  }
});

test("St_IsFoe answers as other == 3 - side, for every pair", () => {
  for (const side of ALL)
    for (const other of ALL) assert.equal(isFoe(side, other), other === 3 - side, `${side} ${other}`);
});
