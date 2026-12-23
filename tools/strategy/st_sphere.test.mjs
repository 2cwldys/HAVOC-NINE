// The walk over the entities near a point (include\st_sphere.inc itself, turned into JavaScript) against a mocked engine and AMXX: the
// engine finds entities without private data, AMXX turns their number into "no entity", and a plain loop over the search then never ends.
//
//   node --test tools/strategy/st_sphere.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const SCR = path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting");
const INC = [path.join(ROOT, "src", "include", "st_sphere.inc"), path.join(SCR, "include", "st_sphere.inc")].find((p) => fs.existsSync(p));

let js = fs.readFileSync(INC, "latin1").replace(/\r\n/g, "\n").replace(/\/\/.*$/gm, "").replace(/^\s*#.*$/gm, "")
  .replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, n, a) => `function ${n}(${a.replace(/const |Float:|\[3\]/g, "")})`)
  .replace(/new Float:lo\[3\], Float:hi\[3\], Float:d, Float:sum;/, "let lo = [0,0,0], hi = [0,0,0], d = 0, sum = 0;")
  .replace(/\bnew /g, "let ");
assert.ok(!/Float:|\bstock\b/.test(js), "the include holds something this test cannot turn into JavaScript");

const MAXCL = 32;
// ents: number -> {x, bare (no private data), free, gone (a player not in the game)}; each a 32 unit box round x
function world(ents, top = 200) {
  const w = { searches: 0 };
  const usable = (i) => i === 0 || (!!ents[i] && !ents[i].free && !(i > MAXCL && ents[i].bare));
  const near = (i, at, r) => {
    const e = ents[i];
    if (!e || e.free || (i <= MAXCL && e.gone)) return false;
    const dx = Math.max(e.x - 16 - at[0], at[0] - e.x - 16, 0);
    return dx * dx < r * r;
  };
  const engfunc = (f, start, at, r) => {
    if (++w.searches > 100000) throw new Error("the search never ends");
    for (let i = (usable(start) ? start : 0) + 1; i < top; i++) if (near(i, at, r)) return i;   // no entity: from the start again
    return 0;
  };
  const env = {
    engfunc, EngFunc_FindEntityInSphere: 1, glb_maxEntities: top, glb_maxClients: MAXCL, global_get: (v) => v,
    pev_valid: (i) => (i > 0 && i < top && usable(i) ? 2 : 0), is_user_connected: (i) => !!ents[i] && !ents[i].gone,
    pev_absmin: "lo", pev_absmax: "hi",
    pev: (i, f, out) => { const s = f === "lo" ? -16 : 16; out[0] = ents[i].x + s; out[1] = s; out[2] = s; },
  };
  const next = new Function(...Object.keys(env), js + "\nreturn st_sphere_next;")(...Object.values(env));
  w.walk = (r = 100, body = () => {}) => {
    const got = [];
    for (let e = 0; (e = next(e, [0, 0, 0], r)) > 0;) { got.push(e); assert.ok(got.length <= top, "the walk never ends"); body(e); }
    return got;
  };
  w.old = (r = 100) => { for (let e = 0; (e = engfunc(1, e, [0, 0, 0], r)) > 0;); };
  return w;
}

test("the plain loop never ends at an entity without private data; the walk passes over it and finds the rest", () => {
  const ents = { 1: { x: 0 }, 40: { x: 10 }, 41: { x: 0, bare: true }, 42: { x: 20 }, 60: { x: 5 }, 70: { x: 900 } };
  assert.throws(() => world(ents).old(), /never ends/);
  assert.deepEqual(world(ents).walk(), [1, 40, 42, 60]);
});

test("several bare ones in a row, one at the end of the list, only bare ones, none at all", () => {
  assert.deepEqual(world({ 40: { x: 0, bare: true }, 41: { x: 0, bare: true }, 42: { x: 900 }, 43: { x: 0 }, 199: { x: 0, bare: true } }).walk(), [43]);
  assert.deepEqual(world({ 50: { x: 0, bare: true } }).walk(), []);
  assert.deepEqual(world({}).walk(), []);
  const all = Object.fromEntries(Array.from({ length: 199 }, (_, i) => [i + 1, { x: 0, bare: true }]));
  const w = world(all);
  assert.deepEqual(w.walk(), Array.from({ length: MAXCL }, (_, i) => i + 1), "players always count");
  assert.ok(w.searches < 300);
});

test("the body may remove the entity it was given: the walk goes on", () => {
  const ents = { 40: { x: 0 }, 41: { x: 0 }, 42: { x: 0 }, 45: { x: 0 } };
  assert.deepEqual(world(ents).walk(100, (e) => { ents[e].free = true; }), [40, 41, 42, 45]);
});

test("the hand step keeps the engine's reach and leaves out a player not in the game", () => {
  assert.deepEqual(world({ 3: { x: 0, free: true }, 4: { x: 0, gone: true }, 5: { x: 0 } }).walk(), [5]);
  const ents = { 1: { x: 0 }, 2: { x: 0, gone: true }, 40: { x: 0 }, 41: { x: 115 }, 42: { x: 117 } };
  assert.deepEqual(world(ents).walk(100, (e) => { ents[e].free = true; }), [1, 40, 41], "a box edge at 99 is in, one at 101 is not");
});

test("no Strategy plugin loops on the engine's search itself", () => {
  const bad = [];
  for (const dir of [path.join(ROOT, "src"), path.join(ROOT, "AMXMODX", "plugins"), SCR]) {
    if (!fs.existsSync(dir)) continue;
    for (const f of fs.readdirSync(dir)) {
      if (/^(st_|ts_strategy).*\.sma$/.test(f) && /EngFunc_FindEntityInSphere|find_ent_in_sphere/.test(fs.readFileSync(path.join(dir, f), "latin1"))) bad.push(path.join(dir, f));
    }
  }
  assert.deepEqual(bad, []);
});
