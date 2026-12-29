// How Strategy's ten guns handle, worked out from the game's own numbers (docs/STRATEGY.txt 10.2a).
//
//   node tools/strategy/gun_handling.mjs [--file <a ts_weapon_info.cpp>]
//
// Three tables: the kick and the spread after 1, 5 and 20 rounds of one burst; the seconds a decent player needs to kill a man of 100 health
// with no armour at 300, 800, 1500 and 2500 units, with the burst length that does it best; and how the two sides' guns compare.
// The rules are mp.dll's: a shot's spread is the base and what the burst has gathered (CTSGun::ScaleSpread: each shot adds
// 2 x recoil x (1 - gap), 0.1 a second goes), a pellet falls at cone x (1 - u^3), damage falls past ten range units as 1 / sqrt, the head
// counts twice and the legs half, the kick is 0.85 of the gun's and its share of return comes after 0.12 s of rest at 9 a second.
// With h9_aim.h (st_aim) each gun is also worked out running from the hip and aimed: what it does to the cone, the growth and the kick, and a
// quarter closer the hand holds the aim that much finer.
// The player is a model, not a man: his aim wanders, he pulls most of the kick down and is a little wrong each time. Compare guns with it, not
// clocks. GPLv3.
import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const SRC = join(dirname(fileURLToPath(import.meta.url)), "../../reTS/dlls/ts_weapon_info.cpp");
const AIM = join(dirname(fileURLToPath(import.meta.url)), "../../reTS/common/h9_aim.h");
// what each gun has from its donor's row: the range unit of its round, rounds a shot, the magazine, the burst it can hold, the yaw of its kick
const DONOR = {
  Halcyon: { range: 150, clip: 30, yaw: -0.35 }, Ripsaw: { range: 170, clip: 30, yaw: -0.35 }, Kestrel: { range: 80, clip: 30, yaw: -0.35 }, Jackal: { range: 90, clip: 32, yaw: -0.35 },
  Monsoon: { range: 150, clip: 100, yaw: -0.35 }, Mauler: { range: 150, clip: 100, yaw: -0.35 }, Meridian: { range: 200, clip: 7, yaw: -0.3, semi: true }, Vulture: { range: 200, clip: 5, yaw: -0.3, semi: true },
  Warden: { range: 90, clip: 12, yaw: 0.35, semi: true }, Breaker: { range: 90, clip: 7, yaw: -0.25, pellets: 8, semi: true, pump: true },
};

export function guns(text) {
  const out = {};
  const h = /h\.flFireRate = ([\d.]+)f;(?:(?!flFireRate)[^])*?h\.flKickReturn = ([\d.]+)f;\s*SetSpartaWeapon\(TSW_HALCYON, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\)/.exec(text);
  out.Halcyon = { rate: +h[1], back: +h[2], spread: +h[3], kick: +h[4], recoil: +h[5], damage: +h[6] };
  for (const m of text.matchAll(/\{TSW_\w+, TSW_\w+, "\S+ (\w+)",[^\n]*?\.wav", (\d+), ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f\}/g))
    out[m[1]] = { rate: +m[3], spread: +m[4], kick: +m[5], recoil: +m[6], damage: +m[7], back: +m[8] };
  for (const [name, g] of Object.entries(out)) {
    Object.assign(g, { pellets: 1 }, DONOR[name]);
    if (g.pump) { g.rate *= 2; g.kick *= 0.35; } // a stroke, then its rack
  }
  return out;
}

/** h9_aim.h's table: { gun: { aims, run, cone, grow, kick, zoom } }. */
export function aims(text = readFileSync(AIM, "utf8")) {
  const out = {};
  for (const m of text.matchAll(/^\s*\{(true|false), (?:true|false), ([-\d.f, ]+)\},\s*\/\/ (\w+)/gm)) {
    const [run, cone, grow, kick, zoom] = m[2].split(",").map(parseFloat);
    out[m[3]] = { aims: m[1] === "true", run, cone, grow, kick, zoom };
  }
  return out;
}

/** The gun as it is in a stance: "hip", "run" (from the hip at a run) or "aim" (standing). */
export function stance(g, a, how) {
  if (how === "run") return { ...g, spread: g.spread + a.run };
  if (how === "aim" && a.aims) return { ...g, spread: g.spread * a.cone, recoil: g.recoil * a.grow, kick: g.kick * a.kick, hand: 1 / a.zoom };
  return g;
}

export const falloff = (range, d) => Math.min(1, 1 / Math.sqrt(Math.max(0.1 * Math.trunc(d / range), 1e-9)));

/** The burst's spread before each round: base and what it gathered. */
export function bloom(g, n, gap = g.rate) {
  let a = 0, dt = 5;
  const out = [];
  for (let i = 0; i < n; i++) {
    a = Math.max(0, a - 0.1 * dt);
    out.push(g.spread + a);
    a = Math.min(0.1, a + (1 - (dt >= 1 ? 0.5 : dt)) * g.recoil * 2);
    dt = gap;
  }
  return out;
}

function rng(seed) { let s = seed; return () => { s = (s + 0x6d2b79f5) | 0; let t = Math.imul(s ^ (s >>> 15), 1 | s); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; }

// a man seen from the front, units from the middle of his chest: [x half, y low, y high, how much a hit counts]
const BODY = [[4.5, 13, 23, 2], [9, -14, 13, 1], [8, -46, -14, 0.5]];
const DEG = Math.PI / 180;

/** Mean seconds from the first round to the kill, in bursts of `len` with `rest` seconds between; null when most tries fail in 10 s. */
export function kill(g, dist, len, rest, tries = 700) {
  const hold = 0.22 * (g.hand ?? 1);
  const r = rng(7), gauss = () => Math.sqrt(-2 * Math.log(1 - r())) * Math.cos(2 * Math.PI * r());
  let sum = 0, done = 0;
  const dmg = g.damage * falloff(g.range, dist);
  for (let k = 0; k < tries; k++) {
    // where the hand holds (degrees from the chest): a slow wander, set right in every burst
    let ox = gauss() * hold, oy = gauss() * hold, kx = 0, ky = 0, a = 0, t = 0, hp = 100, last = -5, shot = 0, clip = g.clip;
    while (t < 10) {
      a = Math.max(0, a - 0.1 * (t - last));
      const cone = g.spread + a;
      let hit = 0;
      for (let p = 0; p < g.pellets; p++) {
        const rad = cone * (1 - r() ** 3), an = r() * 2 * Math.PI;
        const x = (Math.tan((ox + kx) * DEG) + rad * Math.cos(an)) * dist, y = (Math.tan((oy + ky) * DEG) + rad * Math.sin(an)) * dist;
        for (const [hx, lo, hi, m] of BODY) if (Math.abs(x) <= hx && y > lo && y <= hi) { hit += dmg * m; break; }
      }
      hp -= hit;
      if (hp <= 0) break;
      a = Math.min(0.1, a + (1 - Math.min(t - last, 0.5)) * g.recoil * 2);
      last = t;
      // the kick, four fifths of it pulled down as it comes, a quarter of it wrong either way
      const up = g.kick * 0.85;
      ky += up * (0.2 + 0.25 * gauss() * 0.6);
      kx += up * g.yaw * 0.2 + up * 0.25 * gauss() * 0.6;
      let gap = g.rate;
      if (++shot % len === 0) gap = Math.max(gap, rest);
      if (--clip <= 0) { gap = 2.5; clip = g.clip; }
      if (gap > 0.13) { // the trigger rests: the gun gives its share back, the hand comes back on
        const back = 1 - Math.exp(-9 * (gap - 0.12) * g.back), hand = 1 - Math.exp(-gap / 0.22);
        kx *= (1 - back) * (1 - hand); ky *= (1 - back) * (1 - hand);
        ox += (gauss() * hold - ox) * hand; oy += (gauss() * hold - oy) * hand;
      } else { // under fire he still corrects, slowly
        const hand = 1 - Math.exp(-gap / 0.35);
        kx *= 1 - hand; ky *= 1 - hand;
        ox += (gauss() * hold - ox) * hand * 0.5; oy += (gauss() * hold - oy) * hand * 0.5;
      }
      t += gap;
    }
    if (hp <= 0) { sum += t; done++; }
  }
  return done < tries * 0.5 ? null : (sum + (tries - done) * 10) / tries;
}

/** The best way of firing at a distance: [seconds, burst]. */
export function best(g, dist) {
  let top = [Infinity, 0];
  for (const len of g.semi ? [1, 3, 99] : [1, 2, 3, 5, 8, 99])
    for (const rest of len === 99 ? [0] : [0.2, 0.3, 0.45]) {
      const s = kill(g, dist, len, rest);
      if (s !== null && s < top[0] - 0.005) top = [s, len];
    }
  return top;
}

export const DIST = [300, 800, 1500, 2500];

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const at = process.argv.indexOf("--file");
  const all = guns(readFileSync(at > 0 ? process.argv[at + 1] : SRC, "utf8"));
  console.log("spread in units at 1000 units away, the aim's climb in degrees with nobody holding it, after 1 / 5 / 20 rounds; what comes back by itself");
  for (const [n, g] of Object.entries(all)) {
    const b = bloom(g, 20), clip = Math.min(20, g.clip);
    const s = [0, 4, 19].map((i) => (i < g.clip ? (b[i] * 1000).toFixed(1) : "-").padStart(6)), c = [1, 5, 20].map((i) => (i <= clip ? (i * g.kick * 0.85).toFixed(1) : "-").padStart(6));
    console.log(n.padEnd(9), "spread", ...s, "  climb", ...c, `  back ${(g.back * 100).toFixed(0)}%  ${(60 / g.rate).toFixed(0)}/min  ${(g.damage * g.pellets / g.rate).toFixed(0)} damage/s`);
  }
  const A = aims();
  console.log("\nseconds to kill: standing from the hip / running from the hip / standing and aimed");
  for (const [n, g] of Object.entries(all)) {
    const row = DIST.map((d) => ["hip", "run", "aim"].map((h) => { const s = best(stance(g, A[n], h), d)[0]; return (s === Infinity ? "-" : s.toFixed(2)).padStart(5); }).join(" /"));
    console.log(n.padEnd(9), ...row.map((x) => x.padStart(24)));
  }
  console.log("\nseconds to kill (burst length; full: the trigger held), and with the trigger held");
  for (const [n, g] of Object.entries(all)) {
    const row = DIST.map((d) => { const [s, l] = best(g, d); return (s === Infinity ? "-" : `${s.toFixed(2)} (${l === 99 ? "full" : l})`).padStart(12); });
    const held = DIST.map((d) => { const s = kill(g, d, 999, 0); return (s === null ? "-" : s.toFixed(2)).padStart(6); });
    console.log(n.padEnd(9), ...row, "   held", ...held);
  }
}
