// The Strategy plugins know up to four sides. A line that knows only sides 1 and 2 ("side == 1 ? a : b", a clamp to 2,
// "3 - side", one call for 1 and one for 2) gives side 3 or 4 side 2's things. This keeps such lines from coming back.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";

const NAME = String.raw`(?:side|team|owner|taker|winner|foe)\w*(?:\[[^\[\]]*\])?(?:\([^()]*\))?`;
const FORMS = [
  ["a two-side choice", new RegExp(String.raw`\b${NAME}\s*(?:==|!=)\s*[12]\b`, "i")],
  ["a clamp to side 2", new RegExp(String.raw`clamp\([^;]*(?:side|team|owner|taker|arg\b)[^;]*,\s*[01],\s*2\)`, "i")],
  ["3 - side", new RegExp(String.raw`\b3\s*-\s*${NAME}`, "i")],
  ["1..2 only", new RegExp(String.raw`\b${NAME}\s*(?:<=|>)\s*2\b`, "i")],
  ["sides 1 and 2 by hand", /^\s*(marks_clear|open_vote|rows_build|respawn_update)\([12]\b/],
];
// a line that names side 3 or 4, or asks how many play, knows of them
const AWARE = /(==|!=)\s*[34]\b|St_Sides\(\)|ST_SIDES|\bsides\b/;

// file (as a suffix), a piece of the line, why it is right
const ALLOWED = [
  ["st_field.inc", "owner == 1 && prog <= 0", "two-side capture; three and four go through st_zones many_step"],
  ["st_field.inc", "owner == 2 && prog >= 0", "two-side capture"],
  ["st_field.inc", "if (side == 1)", "two-side capture"],
  ["st_field.inc", "if (side == 2)", "two-side capture"],
  ["st_side.inc", "side != 2;", "tsm_classN names two sides' models; three and four return before it"],
  ["st_side.inc", "want && side == 1", "the same"],
  ["st_side.inc", "if (side > 2", "three and four have their own placeholder and faction file"],
  ["st_side.inc", "if (!out[0] && side > 2)", "their faction file"],
  ["st_side.inc", "if (side > 2)", "no two-side line for them"],
  ["st_mech.sma", "!word[0] && s > 2", "their faction file"],
  ["st_menu.sma", "if (side > 2)", "their own colour"],
  ["st_menu.sma", "if (s == 1", "a vehicle's seat"],
  ["st_menu.sma", "else if (s == 2)", "a vehicle's seat"],
  ["st_menu.sma", "s == 1 ? \"Drive\"", "a vehicle's seat"],
  ["st_menu.sma", "s == 1 && type", "a vehicle's seat"],
  ["st_seats.sma", "s == 1 && !st_is_commander", "a vehicle's seat"],
  ["st_factory.inc", "s == 1 && w != ST_WP_ARTY", "a weapon slot"],
  ["st_build.sma", "if (side > 2)", "their own colour"],
  ["st_build.sma", "(side == 1 || side == 2) ? get_cvar_pointer", "st_side1_color and st_side2_color; three and four above"],
  ["st_build.sma", "(side == 1) ?", "the stock colours of sides 1 and 2; three and four have their own"],
  ["st_radar.sma", "if (side <= 2)", "the class lines of sides 1 and 2; else the faction file"],
  ["st_radar.sma", "if (side > 2 &&", "the faction file's card"],
  ["st_radar.sma", "taker <= 2 && prog <= 0", "the two-side ring"],
  ["st_radar.sma", "(taker == 1) ?", "the two-side ring"],
  ["st_radar.sma", "(side == 2) ? 8 : 0", "the first radar format, one bit; games that know four sides get the second"],
  ["st_zones.sma", "g_owner[z] > 2", "three and four have no beacon skin or ring of their own"],
  ["st_zones.sma", "g_taker[z] > 2", "their colour"],
  ["st_zones.sma", "g_taker[z] == 1", "side 1's colour; three and four above, side 2 else"],
  ["st_zones.sma", "g_owner[z] == 1", "side 1's ring"],
  ["st_zones.sma", "g_owner[z] == 2", "side 2's ring; three and four are tinted after"],
  ["st_zones.sma", "(owner == 1) ?", "two-side percent; three and four return before it"],
  ["st_zones.sma", "(taker == 1) ?", "the same"],
  ["ts_strategy.sma", "g_mut_vote", "a vote of yes or no"],
  ["st_radar.sma", "if (side > 2)", "their faction file's model"],
  ["st_factory.sma", "side > 2 && !g_lib_n", "their design sections appear once they have a design"],
  // st_aicmdr is being mended by its own owner: take the line out when it is
  ["st_aicmdr.sma", "clamp(s, 0, 2)", "open"],
];

const files = [
  ...fs.readdirSync("src").filter((f) => /^(st_.*|ts_strategy)\.sma$/.test(f) && f !== "st_aitest.sma").map((f) => `src/${f}`),
  ...fs.readdirSync("src/include").filter((f) => /^st_.*\.inc$/.test(f)).map((f) => `src/include/${f}`),
];

test("no Strategy plugin takes a side that is not 1 for side 2", () => {
  const found = [];
  for (const file of files) {
    let block = false;
    fs.readFileSync(file, "latin1").split(/\r?\n/).forEach((line, i) => {
      if (block) { block = !line.includes("*/"); return; }
      if (/^\s*\/\*/.test(line)) { block = !line.includes("*/"); return; }
      const code = line.replace(/\/\/.*$/, "").replace(/\/\*.*?\*\//g, "");
      if (AWARE.test(code)) return;
      for (const [what, form] of FORMS) {
        if (form.test(code) && !ALLOWED.some(([f, piece]) => file.endsWith(f) && code.includes(piece))) {
          found.push(`${file}:${i + 1}: ${what}: ${code.trim()}`);
          break;
        }
      }
    });
  }
  assert.deepEqual(found, []);
});

test("the form is seen where it stands", () => {
  for (const [line, form] of [["x = side == 1 ? A : B;", 0], ["clamp(side, 0, 2)", 1], ["new e = 3 - side;", 2],
    ["if (team <= 2)", 3], ["\topen_vote(1, false);", 4]]) {
    assert.ok(FORMS[form][1].test(line), line);
  }
});
