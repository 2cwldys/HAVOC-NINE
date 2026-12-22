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
const sides = Number(inc.match(/#define ST_SIDES (\d+)/)[1]);
const js = ["St_IsEnemy", "St_IsSide", "St_IsFoe"].map((n) => `function ${n}(${rule(n)[1]}) {${rule(n)[2]}}`).join("\n");
const [isEnemy, isSide, isFoe] = new Function("ST_SIDES", js + "\nreturn [St_IsEnemy, St_IsSide, St_IsFoe];")(sides);

const ALL = [0, 1, 2, 99];

test("two sides fight", () => assert.equal(sides, 2));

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
