// What the AI may see through haze, without a game: include\h9_ai_sight.inc turned into JavaScript, and held to the client's own fog
// (reTS\cl_dll\h9_weather_calc.h, h9_viewdist_calc.h) and the renderer's (xash3d-h9-patches engine-h9-fogplayers.patch).
//
//   node --test tools/strategy/h9_ai_sight.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => { const f = path.join(ROOT, ...p); return fs.existsSync(f) ? fs.readFileSync(f, "latin1") : null; };
const INC = read("src", "include", "h9_ai_sight.inc") ?? read("H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "h9_ai_sight.inc");

// by-reference floats become one-cell arrays: "&Float:start" is start[0] inside, and a caller passes the array
function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$|^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+([\d.]+).*$/gm, "const $1 = $2;");
  t = t.replace(/^stock Float:H9_SightOf\(\)\n\{[\s\S]*?\n\}/m, "");
  t = t.replace(/^stock (?:bool:|Float:)?(\w+)\(([^)]*)\)\n\{([\s\S]*?)\n\}/gm, (m, name, args, body) => {
    const names = args.split(",").map((a) => a.trim());
    for (const a of names) if (a.startsWith("&")) body = body.replace(new RegExp(`\\b${a.replace(/^&Float:/, "")}\\b`, "g"), "$&[0]");
    return `function ${name}(${names.map((a) => a.replace(/^&?(?:Float:|bool:)?/, "")).join(", ")})\n{${body}\n}`;
  });
  t = t.replace(/\bnew (?:Float:|bool:)?/g, "let ");
  if (/\bstock\b|Float:|#\s*\w/.test(t)) throw new Error("h9_ai_sight.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}
const R = toJs(INC);
const weather = (amount, match, sand, stormy) => { const a = [0], b = [0]; return R.AiSight_Weather(amount, match, sand, stormy, a, b) ? [a[0], b[0]] : null; };
const both = (a, b) => { const s = [a[0]], e = [a[1]]; R.AiSight_Both(s, e, b[0], b[1]); return [s[0], e[0]]; };
const viewdist = (limit, st, a) => { const s = [a[0]], e = [a[1]]; R.AiSight_ViewDist(limit, st, s, e); return [s[0], e[0]]; };
const near = (a, b, by = 1) => assert.ok(Math.abs(a - b) <= by, `${a} is not ${b}`);

test("the numbers are the client's and the renderer's", () => {
  const num = (text, name) => +new RegExp(`\\b${name}\\s*=?\\s*([\\d.]+)f?`).exec(text)[1];
  const wx = read("reTS", "cl_dll", "h9_weather_calc.h"), vd = read("reTS", "cl_dll", "h9_viewdist_calc.h");
  const fp = read("xash3d-h9-patches", "patches", "engine-h9-fogplayers.patch");
  if (wx) for (const [a, b] of [["FOG_NEAR", R.H9FOG_NEAR], ["FOG_SPAN", R.H9FOG_SPAN], ["FOG_NEAREST", R.H9FOG_NEAREST], ["MATCH_FOG_START", R.H9FOG_M_START],
    ["MATCH_FOG_SPAN", R.H9FOG_M_SPAN], ["STORMY_FOG_SPAN", R.H9FOG_M_STORM]]) near(num(wx.slice(wx.indexOf("const float FOG_NEAR")), a), b, 1e-6);
  if (vd) for (const [a, b] of [["FAR_CLIP", R.H9VD_CLIP], ["START_SHARE", R.H9VD_START], ["NEW_START", R.H9VD_NEW], ["STRETCH_MIN", R.H9VD_STRETCH]]) near(num(vd.slice(vd.indexOf("const float " + a)), a), b, 1e-6);
  if (fp) for (const [a, b] of [["H9_FOG_MOST", R.H9FOG_MOST], ["H9_FOG_FAR", R.H9FOG_FAR]]) near(+new RegExp(`#define ${a}\\s+([\\d.]+)`).exec(fp)[1], b, 1e-6);
});

test("the weather's fog: a match, a Strategy sandstorm, roleplay", () => {
  assert.equal(weather(0.01, true, 0, false), null);
  assert.deepEqual(weather(0.5, true, 0, false).map(Math.round), [200, 12200]);
  assert.deepEqual(weather(0.6, true, 1, true).map(Math.round), [200, 2000]);
  assert.deepEqual(weather(0.6, true, 1, false).map(Math.round), [200, 10200]);
  const mid = weather(0.6, true, 0.5, true); // half rolled in
  near(mid[1], 200 + (10000 + 1800) / 2);
  const thick = weather(1, false, 0, false); // out of a match, "all at 910"
  near(thick[1], 910, 1); assert.ok(thick[0] < 0);
});

test("two fogs, and the view distance", () => {
  assert.deepEqual(both([0, 0], [200, 2000]), [200, 2000]);
  assert.deepEqual(both([10000, 45000], [0, 0]), [10000, 45000]);
  const storm = both([10000, 45000], [200, 2000]); // Rustwater in a storm
  near(storm[0], 679.3, 2); near(storm[1], 2391, 3);
  assert.deepEqual(viewdist(0, true, [0, 0]), [0, 0]);
  assert.deepEqual(viewdist(7000, false, [0, 0]), [0, 0]);
  assert.deepEqual(viewdist(60000, true, [0, 0]), [24000, 60000]);
  near(viewdist(60000, true, [10000, 45000])[0], 13333, 1);
  assert.deepEqual(viewdist(60000, true, [200, 2000]), [200, 2000]);
  assert.deepEqual(viewdist(5000, false, [4000, 9000]), [3000, 5000]);
});

test("a man in the fog, as the renderer draws him", () => {
  assert.equal(R.AiSight_Man(0, 0, 0.75), 0);
  assert.equal(R.AiSight_Man(200, 2000, 0.5), 1100);
  near(R.AiSight_Man(200, 2000, 0.8), 1640);
  near(R.AiSight_Man(200, 2000, 1), 3500);
  assert.equal(R.AiSight_Man(-400, -100, 0.5), 1);
  let last = 1e9; // never farther as the storm comes in
  for (let s = 0; s <= 1.0001; s += 0.1) { const w = weather(0.6 * s, true, s, true) ?? [0, 0]; const m = R.AiSight_Man(...both([10000, 45000], w), 0.75); assert.ok(m <= last + 1); last = m; }
});

test("what an AI makes of it", () => {
  assert.equal(R.H9_SightReach(0, 99999), true);
  assert.equal(R.H9_SightReach(1500, 1500), true);
  assert.equal(R.H9_SightReach(1500, 1501), false);
  assert.equal(R.H9_SightBlur(0, 5000), 1);
  assert.equal(R.H9_SightBlur(1500, 900), 1);
  near(R.H9_SightBlur(1500, 1200), 1.5, 1e-6);
  assert.equal(R.H9_SightBlur(1500, 1500), 2);
  assert.equal(R.H9_SightBlur(1500, 9000), 2);
  assert.equal(R.AiSight_Share(0.05), 0);
  assert.equal(R.AiSight_Share(0.5), 1);
  near(R.AiSight_Share(0.12), 0.5, 1e-6);
});
