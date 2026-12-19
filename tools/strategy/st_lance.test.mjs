// STRATEGY's Orbital Lance rules without a game: include\st_lance.inc itself, turned into JavaScript, run against the cases below (who may
// fire where, the beams' pattern and rhythm, a beam's falloff and whom it reaches, where a fleeing unit goes).
//
//   node --test tools/strategy/st_lance.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the file
// st_lance.amxx is compiled from. Its stocks keep to what this can turn: integers and bools, whole-number tables (stock const arrays), a
// by-reference argument (&x) passed here as { v }; the natives and the defines of text are left out. Pawn's whole-number division is kept
// (Math.trunc). A stock it cannot turn fails the first test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_lance.inc"),
  path.join(ROOT, "AMXMODX", "plugins", "include", "st_lance.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_lance.inc"),
].find((p) => fs.existsSync(p));

/** The stocks named St_Lance* and the integer defines into JavaScript. */
function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  const out = [];
  for (const m of t.matchAll(/^#define (ST_\w+)\s+(-?\d+)\s*$/gm)) out.push(`const ${m[1]} = ${m[2]};`);
  for (const m of t.matchAll(/^stock const (\w+)\[\d+\] = \{([^}]*)\};/gm)) out.push(`const ${m[1]} = [${m[2]}];`);
  // each stock: its head, then its body to the closing brace at the line's start
  for (const m of t.matchAll(/^stock (?:bool:)?(St_\w+)\(([^)]*)\)\s*\n\{([\s\S]*?)\n\}/gm)) {
    const [, name, args, bodyRaw] = m;
    const refs = [];
    const params = args.split(",").map((a) => a.trim()).filter(Boolean).map((a) => {
      a = a.replace(/^bool:/, "");
      if (a.startsWith("&")) {
        refs.push(a.slice(1));
        return a.slice(1);
      }
      return a;
    });
    let body = bodyRaw.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
    for (const r of refs) body = body.replace(new RegExp(`\\b${r}\\b`, "g"), `${r}.v`);
    // whole-number division: "(a) / b" and "a / b" of names, numbers and indexed tables
    body = body.replace(/(\([^()]*(?:\([^()]*\)[^()]*)*\)|[\w.]+(?:\[[^\]]+\])?) \/ ([\w.]+(?:\[[^\]]+\])?|\([^()]*\))/g, "Math.trunc($1 / $2)");
    if (/\b(Float|bool):|\bstock\b|#/.test(body)) throw new Error(`st_lance.inc: ${name} holds something this test cannot turn`);
    out.push(`function ${name}(${params.join(", ")}) {${body}\n}`);
  }
  const names = [...out.join("\n").matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(out.join("\n") + "\nreturn {" + names.join(", ") + "};")();
}

const L = toJs(fs.readFileSync(INC, "latin1"));
const spot = (i, n, radius, seed) => {
  const dx = { v: 0 }, dy = { v: 0 };
  L.St_LanceSpot(i, n, radius, seed, dx, dy);
  return [dx.v, dy.v];
};
const base = { on: true, play: true, cmdr: true, res: true, busy: false, cooling: 0, pool: 2000, cost: 600, reserve: 150, inmap: true, gap: true, seen: true };
const why = (o = {}) => {
  const a = { ...base, ...o };
  return L.St_LanceWhy(a.on, a.play, a.cmdr, a.res, a.busy, a.cooling, a.pool, a.cost, a.reserve, a.inmap, a.gap, a.seen);
};

test("the include turns into JavaScript, every rule there", () => {
  for (const n of ["St_LanceWhy", "St_LanceBeams", "St_LanceSpot", "St_LanceBeamAt", "St_LanceRing", "St_LanceFalloff", "St_LanceShare",
    "St_LanceDamage", "St_LanceFlee", "St_LanceInRing"])
    assert.equal(typeof L[n], "function", n);
  const codes = Object.keys(L).filter((k) => /^ST_LANCE_(?!OP_|F_|REASONS)/.test(k)).map((k) => L[k]);
  assert.equal(new Set(codes).size, codes.length, "every reason has its own number");
  assert.equal(L.ST_LANCE_OK, 0);
  assert.equal(Math.max(...codes), L.ST_LANCE_REASONS);
  assert.equal(L.St_LanceCos.length, 16);
  for (let k = 0; k < 16; k++) assert.ok(Math.abs(L.St_LanceCos[k] ** 2 + L.St_LanceSin[k] ** 2 - 1e6) < 2500, `unit circle ${k}`);
});

test("a strike may be fired when every check passes", () => {
  assert.equal(why(), L.ST_LANCE_OK);
});

test("each refusal, in the order a commander is told", () => {
  assert.equal(why({ on: false, play: false, cmdr: false }), L.ST_LANCE_OFF);
  assert.equal(why({ play: false, cmdr: false }), L.ST_LANCE_NOT_PLAY);
  assert.equal(why({ cmdr: false, res: false }), L.ST_LANCE_NOT_CMDR);
  assert.equal(why({ res: false, busy: true }), L.ST_LANCE_LOCKED);
  assert.equal(why({ busy: true, cooling: 30 }), L.ST_LANCE_BUSY);
  assert.equal(why({ cooling: 1, pool: 0 }), L.ST_LANCE_COOLING);
  assert.equal(why({ pool: 749, inmap: false }), L.ST_LANCE_CREDITS); // 749 - 600 < 150: the respawns' reserve stays
  assert.equal(why({ pool: 750 }), L.ST_LANCE_OK);
  assert.equal(why({ inmap: false, gap: false }), L.ST_LANCE_OUTSIDE);
  assert.equal(why({ gap: false, seen: false }), L.ST_LANCE_OWN_TRUCK);
  assert.equal(why({ seen: false }), L.ST_LANCE_UNSEEN);
  assert.equal(why({ cost: 0, reserve: 0, pool: 0 }), L.ST_LANCE_OK);
});

test("the beams' count is held to 1 to 16", () => {
  assert.deepEqual([-3, 0, 1, 7, 16, 40].map(L.St_LanceBeams), [1, 1, 1, 7, 16, 16]);
});

test("the pattern: the first on the rim, each nearer the middle, the last in the middle, never past the radius", () => {
  for (const n of [1, 2, 5, 7, 12, 16])
    for (let seed = 0; seed < 16; seed++) {
      let last = Infinity;
      const seen = new Set();
      for (let i = 0; i < n; i++) {
        const [dx, dy] = spot(i, n, 400, seed);
        const r = Math.hypot(dx, dy);
        assert.ok(r <= 400 + 1, `n ${n} seed ${seed} beam ${i}: ${r}`);
        if (i === n - 1) assert.deepEqual([dx, dy], [0, 0], "the last in the middle");
        // nearer the middle beam by beam, within the seed's tenth
        if (i > 0 && i < n - 1) assert.ok(r <= last * 1.25 + 2, `n ${n} seed ${seed}: beam ${i} at ${r} after ${last}`);
        last = r;
        seen.add(`${dx},${dy}`);
      }
      assert.equal(seen.size, n, "no two beams of a strike on one spot");
    }
  // the first beam of a strike lands within a tenth of the rim
  for (let seed = 0; seed < 16; seed++) {
    const r = Math.hypot(...spot(0, 7, 400, seed));
    assert.ok(r >= 355 && r <= 401, `seed ${seed}: ${r}`);
  }
  // consecutive beams are turned well apart (seven sixteenths of a turn), so the strike walks across the ring
  const a0 = Math.atan2(...spot(0, 7, 400, 3).reverse()), a1 = Math.atan2(...spot(1, 7, 400, 3).reverse());
  let d = Math.abs(a1 - a0) * 180 / Math.PI;
  if (d > 180) d = 360 - d;
  assert.ok(d > 120, `turned ${d} degrees`);
  // two seeds give two patterns
  assert.notDeepEqual(spot(0, 7, 400, 2), spot(0, 7, 400, 9));
  // nothing for a radius of 0 or an index out of range
  assert.deepEqual(spot(0, 7, 0, 3), [0, 0]);
  assert.deepEqual(spot(9, 7, 400, 3), [0, 0]);
  assert.deepEqual(spot(-1, 7, 400, 3), [0, 0]);
});

test("the rhythm: evenly over the span, the last at its end", () => {
  const at = [0, 1, 2, 3, 4, 5, 6].map((i) => L.St_LanceBeamAt(i, 7, 3000));
  assert.deepEqual(at, [0, 428, 857, 1285, 1714, 2142, 3000]);
  for (let i = 1; i < 7; i++) assert.ok(at[i] > at[i - 1]);
  assert.ok(at[6] - at[5] > at[5] - at[4], "the middle's beam comes as its own blow");
  assert.equal(L.St_LanceBeamAt(0, 1, 3000), 0);
  assert.equal(L.St_LanceBeamAt(3, 7, 0), 0);
});

test("the ring is the spread plus a blast: nothing beyond it is hit", () => {
  assert.equal(L.St_LanceRing(400, 192), 592);
  for (let seed = 0; seed < 16; seed++)
    for (let i = 0; i < 7; i++) {
      const r = Math.hypot(...spot(i, 7, 400, seed));
      assert.ok(r + 192 <= L.St_LanceRing(400, 192) + 1);
    }
});

test("a beam's falloff: full in the inner quarter, a fifth at the edge, nothing beyond", () => {
  assert.equal(L.St_LanceFalloff(0, 192), 100);
  assert.equal(L.St_LanceFalloff(48, 192), 100);
  assert.equal(L.St_LanceFalloff(120, 192), 60);
  assert.equal(L.St_LanceFalloff(191, 192), 21);
  assert.equal(L.St_LanceFalloff(192, 192), 0);
  assert.equal(L.St_LanceFalloff(500, 192), 0);
  assert.equal(L.St_LanceFalloff(10, 0), 0);
  let last = 101;
  for (let d = 0; d < 192; d++) {
    const f = L.St_LanceFalloff(d, 192);
    assert.ok(f <= last && f >= 20, `at ${d}: ${f}`);
    last = f;
  }
});

test("whom a beam reaches, and how hard", () => {
  // the enemy in full; vehicles and buildings at st_barrage_structures; the side's own at st_barrage_own
  assert.equal(L.St_LanceShare(L.ST_LT_PLAYER, false, 0, 100), 100);
  assert.equal(L.St_LanceShare(L.ST_LT_MONSTER, false, 0, 100), 100);
  assert.equal(L.St_LanceShare(L.ST_LT_VEHICLE, false, 0, 150), 150);
  assert.equal(L.St_LanceShare(L.ST_LT_BUILDING, false, 0, 50), 50);
  assert.equal(L.St_LanceShare(L.ST_LT_PLAYER, true, 0, 100), 0, "own side spared by default");
  assert.equal(L.St_LanceShare(L.ST_LT_PLAYER, true, 50, 100), 50);
  assert.equal(L.St_LanceShare(L.ST_LT_BUILDING, true, 50, 200), 100);
  assert.equal(L.St_LanceShare(L.ST_LT_BUILDING, false, 0, -10), 0);
  // the whole: 250 at the middle of a beam, 150 at 120 units, a building at the edge 52 (a fifth, whole numbers)
  assert.equal(L.St_LanceDamage(250, 0, 192, L.ST_LT_PLAYER, false, 0, 100), 250);
  assert.equal(L.St_LanceDamage(250, 120, 192, L.ST_LT_PLAYER, false, 0, 100), 150);
  assert.equal(L.St_LanceDamage(250, 191, 192, L.ST_LT_BUILDING, false, 0, 100), 52);
  assert.equal(L.St_LanceDamage(250, 0, 192, L.ST_LT_PLAYER, true, 0, 100), 0);
  assert.equal(L.St_LanceDamage(250, 300, 192, L.ST_LT_PLAYER, false, 0, 100), 0);
});

test("a unit in the ring walks straight out of it, past it", () => {
  const flee = (dx, dy) => {
    const fx = { v: 0 }, fy = { v: 0 };
    L.St_LanceFlee(dx, dy, 592, 200, fx, fy);
    return [fx.v, fy.v];
  };
  for (const [dx, dy] of [[100, 0], [0, -300], [-250, 250], [400, 30], [-7, -590], [1, 1]]) {
    const [fx, fy] = flee(dx, dy);
    const r = Math.hypot(fx, fy);
    assert.ok(r >= 592 + 50, `from ${dx},${dy}: out to ${r}`); // out of the ring with room, whatever the estimate's error
    assert.ok(r <= (592 + 200) * 1.1, `not far past: ${r}`);
    assert.ok(fx * dx + fy * dy > 0, "the way it stood from the mark");
    assert.ok(!L.St_LanceInRing(fx, fy, 592, 0));
  }
  assert.deepEqual(flee(0, 0), [0, -792]);
  assert.equal(L.St_LanceInRing(0, 0, 592, 0), true);
  assert.equal(L.St_LanceInRing(592, 0, 592, 0), true);
  assert.equal(L.St_LanceInRing(593, 0, 592, 0), false);
  assert.equal(L.St_LanceInRing(640, 0, 592, 64), true);
});
