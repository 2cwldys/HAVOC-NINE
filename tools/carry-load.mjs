// carry-load.mjs -- the load ARP_H9Carry works out for a list of things, offline, with the shipped weights.ini (docs\ARP_CARRY.txt, 2 and 5).
//
//   node tools/carry-load.mjs                 the checks below: what each case weighs, and that nothing is counted twice
//   node tools/carry-load.mjs list.json       a case of your own: { "items": [ { "name": "Ammo", "n": 30 }, ... ], "hands": [13, 8], "base": 50 }
//
// An item is { name, n, weapon?, gear?, held?, worn? }: weapon the TS weapon its item is (Apollo RP's gun item or the adventure's gear of a gun:
// ARP_TS's H9_WeaponOfItem), gear true for the adventure's gear of a gun (it stands for that gun in his hands), held true for an item of Apollo RP's
// whose gun ARP_H9Guns holds in his hands (H9Guns_HeldItem), worn true for what he wears (a uniform, the space suit, the shielding on, armour msscript
// marks worn: one unit weighs nothing). hands are the TS weapons he has (ts_weaponstate). The rules are ARP_H9Carry.sma's, read from it: W_CLASS,
// GC_KEY, GC_GRAMS and W_PAIR; weights.ini is H9ApolloRP\base\addons\amxmodx\configs\arp\weights.ini.
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const sma = readFileSync(join(root, "H9ApolloRP/base/addons/amxmodx/scripting/ARP_H9Carry.sma"), "latin1");
const ini = readFileSync(join(root, "H9ApolloRP/base/addons/amxmodx/configs/arp/weights.ini"), "latin1");
const cfg = readFileSync(join(root, "H9ApolloRP/base/addons/amxmodx/configs/arp/arp.cfg"), "latin1");

// ---- the plugin's tables
const block = (re) => { const m = re.exec(sma); if (!m) throw new Error(`not found in ARP_H9Carry.sma: ${re}`); return m[1]; };
const enumBody = block(/enum\s*\{\s*(GC_NONE[\s\S]*?)\}/);
const GC = enumBody.split(/[\s,]+/).map((w) => w.replace(/=.*$/, "")).filter((w) => /^GC_/.test(w) && w !== "GC_COUNT");
const GC_KEY = [...block(/GC_KEY\[GC_COUNT\]\[\]\s*=\s*\{([^}]*)\}/).matchAll(/"([^"]*)"/g)].map((m) => m[1]);
const GC_GRAMS = block(/GC_GRAMS\[GC_COUNT\]\s*=\s*\{([^}]*)\}/).split(",").map(Number);
const W_CLASS = [...block(/W_CLASS\[WEAPONS\]\s*=\s*\{([\s\S]*?)\n\}/).matchAll(/(GC_\w+)/g)].map((m) => GC.indexOf(m[1]));
const pairBody = /W_PAIR\[\]\[2\]\s*=\s*\{([^\n]*)\}/.exec(sma);
const W_PAIR = pairBody ? [...pairBody[1].matchAll(/\{(\d+),(\d+)\}/g)].map((m) => [Number(m[1]), Number(m[2])]) : [];
if (W_CLASS.length !== 46) throw new Error(`W_CLASS has ${W_CLASS.length} weapons, 46 expected`);

// ---- weights.ini, as weights_read reads it
const grams = (t) => Math.max(0, Math.round(parseFloat(t) * 1000));
const classG = GC_GRAMS.slice();
const rules = [];
for (let line of ini.split(/\r?\n/)) {
  line = line.trim();
  if (!line || line[0] === ";" || line[0] === "#" || line.startsWith("//")) continue;
  const eq = line.indexOf("=");
  if (eq < 1) continue;
  const key = line.slice(0, eq).trim().replace(/^"(.*)"$/, "$1"), value = line.slice(eq + 1).trim();
  if (!key || !/^[\d.]/.test(value)) continue;
  if (key[0] === "@") {
    const c = GC_KEY.findIndex((k, i) => i > 0 && k.toLowerCase() === key.toLowerCase());
    if (c > 0) classG[c] = grams(value);
    continue;
  }
  rules.push({ key, g: grams(value) });
}
const cvar = (name, dflt) => { const m = new RegExp(`^${name}\\s+"([^"]*)"`, "m").exec(cfg); return m ? Number(m[1]) : dflt; };
const defaultG = grams(String(cvar("arp_h9_carry_default", 0.3)));

const wordChar = (c) => /[A-Za-z0-9_.\-]/.test(c);
const hasWords = (name, words) => {
  const n = name.toLowerCase(), w = words.toLowerCase();
  for (let from = 0; from + w.length <= n.length;) {
    const at = n.indexOf(w, from);
    if (at < 0) return false;
    const before = at === 0 || !wordChar(name[at - 1]), after = at + w.length >= name.length || !wordChar(name[at + w.length]);
    if (before && after) return true;
    from = at + 1;
  }
  return false;
};
const byName = (name) => {
  const own = rules.find((r) => r.key.toLowerCase() === name.toLowerCase());
  if (own) return own.g;
  let best = null;
  for (const r of rules) if ((!best || r.key.length > best.key.length) && hasWords(name, r.key)) best = r;
  return best ? best.g : defaultG;
};
// kind_grams: a gun's item weighs its class
const unitGrams = (it) => (it.weapon > 0 && W_CLASS[it.weapon] > 0 ? classG[W_CLASS[it.weapon]] : byName(it.name));

// ---- the load: items_count, guns_count and worn_count of ARP_H9Carry
export function load(c) {
  const gearGun = new Array(46).fill(0), lines = [];
  let items = 0, guns = 0, worn = 0;
  for (const it of c.items ?? []) {
    const n = it.n ?? 1, u = unitGrams(it);
    items += n * u;
    if (it.gear && it.weapon > 0) gearGun[it.weapon] += n;
    if (it.worn && n > 0) worn += u;
    lines.push({ name: it.name, n, unit: u, all: n * u - (it.worn ? u : 0) });
  }
  const hands = new Set(c.hands ?? []);
  for (const w of hands) {
    if (!(w > 0 && w < 46) || W_CLASS[w] <= 0 || gearGun[w] > 0) continue;
    if ((c.items ?? []).some((it) => it.held && it.weapon === w)) continue; // H9Guns_HeldItem: in its item
    const pair = W_PAIR.find((p) => p[0] === w);
    if (pair && hands.has(pair[1])) continue; // the single beside its pair: the pair weighs both
    guns += classG[W_CLASS[w]];
    lines.push({ name: `(in hand) weapon ${w} ${GC_KEY[W_CLASS[w]]}`, n: 1, unit: classG[W_CLASS[w]], all: classG[W_CLASS[w]] });
  }
  const total = Math.max(0, items + guns - worn);
  return { items, guns, worn, total, lines: lines.sort((a, b) => b.all - a.all) };
}

const kg = (g) => (g / 1000).toFixed(g % 100 ? 2 : 1).replace(/\.0$/, "");
function show(title, c) {
  const r = load(c), cap = (c.base ?? cvar("arp_h9_carry_base", 50)) * 1000 + (c.capacity ?? 0);
  console.log(`${title}: ${kg(r.total)} of ${kg(cap)} kg (${Math.floor((r.total * 100) / cap)}%)  [items ${kg(r.items)}, guns in hand ${kg(r.guns)}, worn -${kg(r.worn)}]`);
  for (const l of r.lines) console.log(`    ${l.name}: ${kg(l.unit)} kg${l.n > 1 ? ` (x${l.n}: ${kg(l.all)} kg)` : l.all !== l.unit ? `, worn: ${kg(l.all)} kg` : ""}`);
  return r;
}

if (process.argv[2]) {
  show(process.argv[2], JSON.parse(readFileSync(process.argv[2], "utf8")));
  process.exit(0);
}

// ---- the checks
let fails = 0;
const expect = (what, got, want) => {
  const ok = got === want;
  if (!ok) fails++;
  console.log(`  ${ok ? "ok  " : "FAIL"} ${what}: ${kg(got)} kg${ok ? "" : `, expected ${kg(want)}`}`);
};
console.log(`weights.ini: ${rules.length} rules; @ classes ${GC_KEY.slice(1).map((k, i) => `${k} ${kg(classG[i + 1])}`).join(", ")}; default ${kg(defaultG)}\n`);

// an ordinary spacer: the case the owner saw (a suit, oxygen, ammo, armour, a fuel can, a rifle in hand)
let r = show("a spacer's loadout", { items: [
  { name: "Space Suit", worn: true }, { name: "Oxygen Tank", n: 2 }, { name: "5.56mm Ammo", n: 30 }, { name: "Leather Vest", worn: true },
  { name: "Ship Fuel" }, { name: "First Aid Kit", n: 2 }, { name: "Soda", n: 3 }], hands: [13] });
expect("the suit and the vest worn weigh nothing; an AK-47 TS gave him is a rifle", r.total, 2000 + 3000 + 2000 + 600 + 1200 + 2500);

// the adventure's gear of a gun in a cell and the same gun in his hands: the item alone
r = show("gear Benelli M3 in a cell and in hand", { items: [{ name: "Benelli M3", weapon: 4, gear: true }], hands: [4] });
expect("gear gun counted once (as its item)", r.total, classG[W_CLASS[4]]);

// Apollo RP's gun item that ARP_H9Guns holds in his hands, and the gun itself
r = show("ARP M4A1 held by its item", { items: [{ name: "M4A1", weapon: 5, held: true }], hands: [5] });
expect("held gun counted once (as its item)", r.total, classG[W_CLASS[5]]);

// Apollo RP's gun item used up as the gun came out (arp_h9_guns_held 0): the gun in his hands alone
r = show("ARP M4A1 taken out (item used up)", { items: [], hands: [5] });
expect("a gun in hand no item stands for", r.total, classG[W_CLASS[5]]);

// a second gun item in a cell beside the one in his hands: two guns, both count
r = show("two M4A1 items, one held", { items: [{ name: "M4A1", weapon: 5, n: 2, held: true }], hands: [5] });
expect("two items, one of them in the hands", r.total, 2 * classG[W_CLASS[5]]);

// akimbo: TS holds the single Beretta beside the pair
r = show("akimbo Berettas (TS holds 2 and 8)", { items: [], hands: [2, 8] });
expect("the pair alone, not the single beside it", r.total, classG[W_CLASS[8]]);

// gear armour and ammunition: by their names, never as a gun
r = show("gear armour and special ammo, unworn", { items: [{ name: "Leather Vest" }, { name: "Special Ammo", n: 40 }] });
expect("Vest 1.5 and 40 boxes of 0.1", r.total, 1500 + 4000);

// the uniform worn with a second one in the pack: one weighs nothing, the other counts
r = show("two uniforms, one worn", { items: [{ name: "Republic Uniform", n: 2, worn: true }] });
expect("the second uniform counts", r.total, byName("Republic Uniform"));

console.log(fails ? `\n${fails} check(s) FAILED` : "\nevery check passed");
process.exit(fails ? 1 : 0);
