// Checks the recipes of the crafting benches (configs/arp/crafting.ini and crafting_<bench>.ini, ARP_H9Craft) without a server:
//   node tools/check_crafting.mjs [another folder with crafting.ini and the benches' crafting_<word>.ini]
// Every item, gear script, sound and number in it is real, and no recipe is a way to print money: what can be bought in the shops of the two roleplay maps, made into
// something at a bench and sold again for more than it cost. Prices swing (arp_h9_market, 70 to 140 percent), so the cheapest day to buy is set against the best day to sell.
// Three more rules, for what no shop sells (what the trash cans give costs somebody's time, and is worth what the scrap dealer pays for it):
//   what a recipe makes sells for at most twice what went into it would have brought, and its price (EASE more for small things)
//   a bench-made gun never sells for more than what went into it, at its best grade on the best day (arp_h9_craft_resale)
//   a gun from nothing is hard: GUN_PARTS crafted parts, GUN_STAGES crafts deep, GUN_JUNK pieces of junk, skill GUN_SKILL and a chance to fail; rebuilding one takes crafted parts too
// Exit 0: nothing wrong.
import { readFileSync, existsSync, readdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const AMXX = join(ROOT, "H9XASH/ts/addons/amxmodx");
const DIR = process.argv[2] ?? join(AMXX, "configs/arp");
const read = (p) => readFileSync(p, "latin1").replace(/\r/g, "");
const EASE = 10, GUN_PARTS = 4, GUN_STAGES = 3, GUN_JUNK = 60, GUN_SKILL = 6, REBUILD_PARTS = 2;
// what the gun shop takes the adventure's guns for (ARP_TS H9_WeaponOfItem)
const GUNS = { gun_sawedoff: "sawed-off shotgun", gun_beretta: "akimbo beretta 92fs", gun_ak47: "kalashnikova ak-47", gun_m3: "benelli m3", gun_m60: "u.s. ordnance m60e3", gun_laserrifle: "laser rifle", gun_mininglaser: "mining laser", gun_mg42: "red laser mg42", gun_smartpistol: "smart pistol", gun_smartsmg: "smart smg", blade_combatknife: "combat knife" };
const BEST_WORTH = 2.2, WORST_WORTH = 0.75 * 0.2; // msscript's salecalc.h: a Singular gun as new, a Worn one that is broken
const bad = [];
const note = [];

// ---- what there is
const items = new Set(); // the names the plugins register, small letters
for (const f of readdirSync(join(AMXX, "scripting")).filter((x) => /^ARP_.*\.sma$/.test(x))) {
  const text = read(join(AMXX, "scripting", f));
  for (const m of text.matchAll(/(?:ARP_RegisterItem|RegisterItem\w*|register_item)\s*\(\s*"([^"]+)"/g)) items.add(m[1].toLowerCase());
  for (const m of text.matchAll(/\{\s*"([A-Z0-9.][^"]{2,32})"/g)) items.add(m[1].toLowerCase()); // tables of items (the trash cans', the guns')
}
for (const m of read(join(ROOT, "docs/ARP_ITEMS.txt")).matchAll(/^\s+\d+\s+(?:\d+|-)\s+(\S.*?)(?:\s{2,}|$)/gm)) items.add(m[1].trim().toLowerCase());
const scripts = new Set();
(function walk(dir) {
  for (const e of readdirSync(dir, { withFileTypes: true })) {
    if (e.isDirectory()) walk(join(dir, e.name));
    else if (e.name.endsWith(".script")) scripts.add(e.name.slice(0, -7).toLowerCase());
  }
})(join(ROOT, "msscript/scripts"));
// the kinds that msscript has of its own, beside its scripts
for (const f of ["rolls.cpp", "classes.cpp"]) for (const m of read(join(ROOT, "msscript/src/character", f)).matchAll(/"([a-z]+_[a-z0-9_]+)"/g)) scripts.add(m[1]);
const cvar = (name, or) => Number((read(join(AMXX, "configs/arp/arp.cfg")).match(new RegExp("^" + name + '\\s+"?([\\d.]+)', "m")) ?? [0, or])[1]);
const LOW = cvar("arp_h9_market_min", 70) / 100, HIGH = cvar("arp_h9_market_max", 140) / 100, BEST = cvar("arp_h9_craft_skill_bonus", 1), RESALE = cvar("arp_h9_craft_resale", 15) / 100;

// ---- the shops
const sells = new Map(), buys = new Map(); // a shop sells it for at least; buys it for at most
let any = 0; // the most a salesman who takes anything pays, as a part of its price
for (const map of ["h9_tsrp_hive", "h9_tsrp_newbyzantium"]) {
  const p = join(AMXX, "configs/arp/maps", map, "npcs.ini");
  if (!existsSync(p)) continue;
  for (const m of read(p).matchAll(/^\s*buy\s+"\*\s+(\d+)"/gm)) any = Math.max(any, Number(m[1]) / 100);
  for (const m of read(p).matchAll(/^\s*(sell|buy)\s+"(\S+)\s+(\d+)"/gm)) {
    const name = m[2].replace(/_/g, " ").toLowerCase(), n = Number(m[3]);
    if (m[1] === "sell") sells.set(name, Math.min(sells.get(name) ?? Infinity, n));
    else buys.set(name, Math.max(buys.get(name) ?? 0, n));
  }
}

// ---- the file
const GRADES = ["worn", "sound", "fine", "prized", "singular"];
const EFFECTS = { heal: 100, armor: 100, hunger: 100, thirst: 100, credits: 1e6, xp: 1e5 };
const kinds = [], groups = new Map(), sets = new Map(), recipes = [];
const linesOf = (f) => read(join(DIR, f)).split("\n").map((l) => l.replace(/(^|\s);.*$/, "").trim());
// the shared file, then the one of each kind in [benches]
const shared = linesOf("crafting.ini"), words = [];
for (let i = shared.findIndex((l) => /^\[benches\]$/i.test(l)) + 1; i > 0 && i < shared.length && !shared[i].startsWith("["); i++) if (shared[i].includes("=")) words.push(shared[i].split("=")[0].trim().toLowerCase());
const files = [{ name: "crafting.ini", kind: words[0], lines: shared }];
for (const w of words) {
  const name = `crafting_${w}.ini`;
  if (existsSync(join(DIR, name))) files.push({ name, kind: w, lines: linesOf(name) });
  else note.push(`${name} is not there: the bench "${w}" has only the recipes that name it`);
}
for (const f of readdirSync(DIR)) if (/^crafting_.*\.ini$/.test(f) && !words.includes(f.slice(9, -4))) bad.push(`${f}: [benches] has no "${f.slice(9, -4)}", so nothing reads it`);
let part = "", r = null;
for (const file of files) for (const [i, l] of (part = "", r = null, file.lines).entries()) {
  if (!l) continue;
  if (l.startsWith("[")) {
    part = l.slice(1, -1);
    r = null;
    if (!/^(sounds|items|materials|benches)$/i.test(part)) recipes.push((r = { name: part, at: i + 1, bench: file.kind, in: [], keep: [], out: [], fail: [], effects: [], letters: new Map(), chance: 100, price: 0, time: 5, xp: 0, skill: 0 }));
    continue;
  }
  const at = l.indexOf("=");
  if (at < 0) {
    bad.push(`${file.name} line ${i + 1}: "${l}" has no =`);
    continue;
  }
  const k = l.slice(0, at).trim(), v = l.slice(at + 1).trim(), low = k.toLowerCase();
  if (/^benches$/i.test(part) && file.name !== "crafting.ini") bad.push(`${file.name}: [benches] is read from crafting.ini alone`);
  else if (/^benches$/i.test(part)) {
    const [item, model] = v.split(",").map((x) => x.trim());
    kinds.push(low);
    items.add((item ?? "").toLowerCase());
    if (!/^[a-z0-9_]{1,15}$/.test(low) || low === "any" || !item || item.length > 32) bad.push(`[benches] ${k}: a word of up to 15 letters = an item, a model`);
    if (!model || !existsSync(join(ROOT, "H9XASH/ts", model))) bad.push(`[benches] ${k}: there is no ${model}`);
  } else if (/^items$/i.test(part)) {
    items.add(low);
    if (k.length > 32) bad.push(`[items] ${k}: longer than 32 letters`);
  } else if (/^materials$/i.test(part)) groups.set(low, v.split(",").map((x) => x.trim().replace(/\s+[\d.]+$/, "").toLowerCase()));
  else if (/^sounds$/i.test(part)) {
    const [set, what] = low.split(".");
    sets.set(set, true);
    if (what === "sparks") continue;
    for (const s of v.split(",").map((x) => x.trim()))
      if (!["ts", "valve"].some((d) => existsSync(join(ROOT, "H9XASH", d, "sound", s)))) note.push(`[sounds] ${k}: sound/${s} is not among the files here (it may be in a pak or come with the game)`);
  } else if (!r) bad.push(`${file.name} line ${i + 1}: belongs to no recipe`);
  else {
    const thing = () => {
      const m = v.match(/^(.*?)(?:\s+x(\d+))?$/);
      return { what: m[1].toLowerCase(), n: Number(m[2] ?? 1) };
    };
    if (["in", "keep", "out", "fail"].includes(low)) r[low].push(thing());
    else if (low === "pattern") r.pattern = v;
    else if (/^[a-z]$/i.test(k)) r.letters.set(k, thing());
    else if (low === "effect") r.effects.push(v.toLowerCase());
    else if (["gear", "best", "sounds", "bench", "grade"].includes(low)) r[low] = v.toLowerCase();
    else if (["time", "chance", "skill", "xp", "price"].includes(low)) {
      if (!/^\d+$/.test(v)) bad.push(`[${r.name}] ${low}: "${v}" is no whole number`);
      r[low] = Number(v);
    } else bad.push(`[${r.name}] "${k}" is no word of a recipe`);
  }
}

// ---- each recipe
const known = (what, made) => {
  if (items.has(what)) return true;
  const [script, rest] = what.split("#");
  if (rest !== undefined) return scripts.has(script) && (/^[0-9a-f-]+$/.test(rest) || (!made && (rest === "any" || GRADES.includes(rest))));
  return !made && groups.has(what);
};
for (const [g, list] of groups) for (const x of list) if (!known(x.split("#")[0] === x ? x : x, false)) bad.push(`[materials] ${g}: there is no "${x}"`);
const names = new Set();
for (const x of recipes) {
  const say = (t) => bad.push(`[${x.name}] ${t}`);
  if (names.has(x.name.toLowerCase())) say("is there twice");
  names.add(x.name.toLowerCase());
  if (x.pattern) {
    const count = new Map();
    const rows = [...x.pattern.matchAll(/"([^"]*)"/g)].map((m) => m[1]);
    if (!rows.length || rows.length > 3 || rows.some((q) => q.length > 3 || !q.length)) say("pattern: up to three rows of up to three tiles");
    for (const c of rows.join("")) if (c !== ".") count.set(c, (count.get(c) ?? 0) + 1);
    for (const [c, n] of count) {
      if (!x.letters.has(c)) say(`pattern: ${c} is not explained`);
      else x.in.push({ what: x.letters.get(c).what, n: x.letters.get(c).n * n });
    }
    for (const c of x.letters.keys()) if (!count.has(c)) say(`${c} is not in the pattern`);
  }
  if (!x.in.length) say("nothing goes in");
  if (!x.out.length && !x.gear && !x.effects.length) say("nothing comes out");
  for (const i of [...x.in, ...x.keep]) if (!known(i.what, false)) say(`there is no "${i.what}"`);
  for (const i of [...x.out, ...x.fail]) if (!known(i.what, true)) say(`there is no "${i.what}"`);
  if (x.gear && !scripts.has(x.gear)) say(`gear: there is no script ${x.gear}`);
  if (x.best && !GRADES.includes(x.best)) say(`best: ${x.best} is no grade`);
  for (const w of (x.bench ?? kinds[0] ?? "any").split(",").map((y) => y.trim())) if (w !== "any" && !kinds.includes(w)) say(`bench: there is no kind "${w}"`);
  if (x.sounds && !sets.has(x.sounds)) say(`sounds: there is no set ${x.sounds}`);
  for (const e of x.effects) {
    const [w, n] = e.split(/\s+/);
    if (w !== "event" && !(Number(n) > 0 && Number(n) <= (EFFECTS[w] ?? 0))) say(`effect: "${e}"`);
  }
  if (x.chance < 1 || x.chance > 100) say("chance: 1 to 100");
  if (x.time < 1 || x.time > 600) say("time: 1 to 600 seconds");
}

// ---- money: the least a thing can cost, over as many recipes as it takes
const cost = new Map([...sells].map(([k, v]) => [k, v * LOW]));
// a group may hold an item of its own name (solder = Solder 1): there the member is the item
const costOf = (what, item = false) => {
  if (!item && groups.has(what)) return Math.min(...groups.get(what).map((w) => costOf(w, w === what)));
  return cost.get(what) ?? Infinity;
};
for (let again = true, turns = 0; again && turns < 50; turns++) {
  again = false;
  for (const x of recipes) {
    const spent = x.in.reduce((s, i) => s + costOf(i.what) * i.n, 0) + x.price;
    const odds = Math.min(1, (x.chance + 100 * BEST) / 100); // the best crafter there can be
    for (const o of x.out) {
      const each = spent / odds / o.n;
      if (each < (cost.get(o.what) ?? Infinity) - 1e-9) {
        cost.set(o.what, each);
        again = true;
      }
    }
  }
}
for (const x of recipes) {
  const spent = x.in.reduce((s, i) => s + costOf(i.what) * i.n, 0) + x.price;
  const got = x.out.reduce((s, o) => s + (buys.get(o.what) ?? 0) * HIGH * o.n, 0) + x.effects.reduce((s, e) => s + (e.startsWith("credits ") ? Number(e.slice(8)) : 0), 0);
  if (got > spent) bad.push(`[${x.name}] prints money: bought for ${spent.toFixed(0)}, sold for ${got.toFixed(0)}`);
}

// ---- what is sold again
// on a day like any other: the best buyer's price, else what the one who takes anything gives (5 for what nobody sells, ARP_NPCs ANY_PAY)
const worth = (what, item = false) => {
  if (!item && groups.has(what)) return Math.min(...groups.get(what).map((w) => worth(w, w === what)));
  const gun = GUNS[what.split("#")[0]];
  if (gun) return (buys.get(gun) ?? 5) * WORST_WORTH;
  return Math.max(buys.get(what) ?? 0, sells.has(what) ? sells.get(what) * any : any ? 5 : 0);
};
const makers = new Map();
for (const x of recipes) for (const o of x.out) makers.set(o.what, [...(makers.get(o.what) ?? []), { x, n: o.n }]);
const easiest = (what) => (groups.has(what) ? groups.get(what).filter((w) => w !== "ship scrap") : [what]);
const found = new Set([...read(join(AMXX, "configs/arp/trash.ini")).matchAll(/^"([^"]+)"/gm)].map((m) => m[1].toLowerCase()));
// pieces of what is found or bought that one takes, and how many crafts lie one after another
const junk = (what, deep = 0) => Math.min(...easiest(what).map((w) => (deep > 9 || found.has(w) || !makers.has(w) ? 1 : Math.min(...makers.get(w).map((m) => m.x.in.reduce((s, i) => s + junk(i.what, deep + 1) * i.n, 0) / m.n / Math.min(1, m.x.chance / 100))))));
const stages = (what, deep = 0) => Math.min(...easiest(what).map((w) => (deep > 9 || !makers.has(w) ? 0 : 1 + Math.min(...makers.get(w).map((m) => Math.max(...m.x.in.map((i) => stages(i.what, deep + 1))))))));
for (const x of recipes) {
  const say = (t) => bad.push(`[${x.name}] ${t}`);
  const into = x.in.reduce((s, i) => s + worth(i.what) * i.n, 0);
  const out = x.out.reduce((s, o) => s + worth(o.what) * o.n, 0);
  if (out > 2 * into + x.price + EASE) say(`is sold for ${out.toFixed(0)}, and what goes in for ${into.toFixed(0)}: too good a trade`);
  if (!x.gear || !/^(gun|blade|swords)_/.test(x.gear)) continue;
  const name = GUNS[x.gear];
  if (!name && x.gear.startsWith("gun_")) {
    say(`say in tools/check_crafting.mjs (GUNS) what the gun shop takes ${x.gear} for`);
    continue;
  }
  const most = (buys.get(name) ?? 5) * BEST_WORTH * HIGH * RESALE;
  if (most > into * LOW + x.price + EASE) say(`its gun is sold for up to ${most.toFixed(0)}, and what goes in is worth ${(into * LOW + x.price).toFixed(0)}`);
  if (!x.gear.startsWith("gun_")) continue;
  const again = x.in.some((i) => i.what.startsWith(x.gear + "#"));
  const parts = x.in.filter((i) => stages(i.what) >= 1 && !GUNS[i.what.split("#")[0]]).reduce((s, i) => s + i.n, 0);
  if (parts < (again ? REBUILD_PARTS : GUN_PARTS)) say(`${parts} crafted parts: too easy for a gun`);
  if (again) continue;
  const deep = 1 + Math.max(...x.in.map((i) => stages(i.what))), pieces = x.in.reduce((s, i) => s + junk(i.what) * i.n, 0) / (x.chance / 100);
  if (deep < GUN_STAGES || pieces < GUN_JUNK || x.skill < GUN_SKILL || x.chance > 85) say(`too easy for a gun: ${deep} crafts deep, ${pieces.toFixed(0)} pieces, skill ${x.skill}, chance ${x.chance}`);
  else note.push(`[${x.name}] ${deep} crafts deep, about ${pieces.toFixed(0)} found things, sold for at most ${most.toFixed(0)}`);
}

// ---- a bench: bought, or built
for (const x of recipes) {
  if (!x.out.some((o) => / bench$/.test(o.what))) continue;
  const what = x.out[0].what, pieces = x.in.reduce((s, i) => s + (/ bench$/.test(i.what) ? 0 : junk(i.what) * i.n), 0), odds = x.chance / 100;
  note.push(`[${x.name}] ${sells.has(what) ? `bought for ${sells.get(what)}, or` : "sold nowhere;"} built with about ${pieces.toFixed(0)} found or bought things${x.in.some((i) => / bench$/.test(i.what)) ? " and a Crafting Bench" : ""}, and ${x.price}; ${x.chance} percent`);
}

for (const t of note) console.log("note  " + t);
for (const t of bad) console.log("WRONG " + t);
console.log(`${recipes.length} recipes, ${groups.size} groups, ${sets.size} sets of sounds, ${items.size} items and ${scripts.size} scripts known: ${bad.length} wrong`);
process.exit(bad.length ? 1 : 0);
