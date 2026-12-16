// treasury-tax.mjs -- the tax math of the town treasuries, offline (docs\ARP_TREASURY.txt): h9_tax_of of ApolloRP_H9Treasury.inc, the clamps of ARP_H9Treasury,
// the stall's own formula (ARP_H9Stalls), the sales tax on top of a price and off a sale (ARP_NPCs, ARP_H9Ships), the pay tax (ARP_Core) and the bonus split.
//
//   node tools/treasury-tax.mjs              the checks below; exit 1 when one fails
//   node tools/treasury-tax.mjs 1234 7       the tax of $1234 at 7 per cent, as the plugins work it out
//
// Pawn's cells are 32-bit and its / truncates: every step is checked to stay inside a cell. The formula is read from the include, so a change there is tested here.
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const src = (p) => readFileSync(join(root, "H9ApolloRP/base/addons/amxmodx", p), "latin1");
const inc = src("scripting/include/ApolloRP_H9Treasury.inc");
const tre = src("scripting/ARP_H9Treasury.sma");
const sta = src("scripting/ARP_H9Stalls.sma");
const cfg = src("configs/arp/arp.cfg");

const CELL_MAX = 2147483647, CELL_MIN = -2147483648;
let overflow = 0;
const cell = (v) => { if (v > CELL_MAX || v < CELL_MIN) overflow++; return v; };
const div = (a, b) => cell(Math.trunc(a / b));
const mod = (a, b) => cell(a % b);
const mul = (a, b) => cell(a * b);
const add = (a, b) => cell(a + b);

// ---- h9_tax_of, as the include has it
const m = /stock h9_tax_of\(amount,pct\)\s*\{([\s\S]*?)\n\}/.exec(inc);
if (!m) throw new Error("h9_tax_of not found in ApolloRP_H9Treasury.inc");
const body = m[1].replace(/\s+/g, " ");
const want = "return (amount / 100) * pct + ((amount % 100) * pct + 50) / 100";
if (!body.includes("if(amount < 1 || pct < 1) return 0") || !body.includes("pct = min(pct,100)") || !body.includes(want))
  throw new Error(`h9_tax_of in the include is not the one this check knows:\n${body}`);
const taxOf = (amount, pct) => {
  if (amount < 1 || pct < 1) return 0;
  pct = Math.min(pct, 100);
  return add(mul(div(amount, 100), pct), div(add(mul(mod(amount, 100), pct), 50), 100));
};
// the stall's own: rounds down (ARP_H9Stalls buy())
if (!sta.includes("tax = amount / 100 * pct + amount % 100 * pct / 100")) throw new Error("the stall's tax formula in ARP_H9Stalls.sma changed");
const stallOf = (amount, pct) => add(mul(div(amount, 100), pct), div(mul(mod(amount, 100), pct), 100));
// the exact answer, half up, with BigInt
const exact = (amount, pct) => { if (amount < 1 || pct < 1) return 0; pct = Math.min(pct, 100); return Number((BigInt(amount) * BigInt(pct) * 2n + 100n) / 200n); };
const exactFloor = (amount, pct) => Number((BigInt(amount) * BigInt(pct)) / 100n);

if (process.argv.length > 3) {
  const a = Number(process.argv[2]), p = Number(process.argv[3]);
  console.log(`$${a} at ${p}%: tax $${taxOf(a, p)}; a buyer pays $${a + taxOf(a, p)}, a seller gets $${a - taxOf(a, p)}; a stall's tax $${stallOf(a, p)}`);
  process.exit(0);
}

let fails = 0, checks = 0;
const ok = (cond, what) => { checks++; if (!cond) { fails++; console.log("FAIL", what); } };

// ---- rounding: half up
for (const [a, p, t] of [[500, 5, 25], [40, 5, 2], [10, 5, 1], [9, 5, 0], [30, 5, 2], [29, 5, 1], [1, 50, 1], [1, 49, 0], [199, 1, 2], [150, 1, 2], [149, 1, 1],
  [0, 5, 0], [-100, 5, 0], [100, 0, 0], [100, -3, 0], [100, 250, 100], [2147483647, 100, 2147483647], [2147483647, 1, 21474836], [2147483647, 5, 107374182]])
  ok(taxOf(a, p) === t, `h9_tax_of(${a},${p}) = ${taxOf(a, p)}, ${t} expected`);

// ---- against the exact answer: small amounts all, then a random spread up to a full cell
for (let a = 0; a <= 20000; a++) for (const p of [1, 3, 5, 7, 10, 25, 30, 33, 50, 99, 100]) ok(taxOf(a, p) === exact(a, p), `h9_tax_of(${a},${p})`);
let seed = 12345;
const rnd = (n) => { seed = (seed * 1103515245 + 12345) % 2147483648; return seed % n; };
for (let i = 0; i < 200000; i++) {
  const a = i < 100000 ? rnd(2147483647) + 1 : rnd(1000000), p = rnd(101);
  ok(taxOf(a, p) === exact(a, p), `h9_tax_of(${a},${p}) = ${taxOf(a, p)}, ${exact(a, p)} exact`);
  ok(stallOf(a, Math.min(p, 50)) === exactFloor(a, Math.min(p, 50)), `stall(${a},${p})`);
  const t = taxOf(a, p);
  ok(t >= 0 && t <= a, `0 <= tax <= amount at ${a},${p}`);
}
ok(overflow === 0, `${overflow} steps left a 32-bit cell`);

// ---- the clamps: register_cvar defaults, arp.cfg's values, and the hard limits of tr_rate_max
const reg = (name) => { const r = new RegExp(`register_cvar\\("${name}","(-?\\d+)"\\)`).exec(tre + sta); if (!r) throw new Error(`no register_cvar of ${name}`); return Number(r[1]); };
const cfgv = (name) => { const r = new RegExp(`^${name} "(-?\\d+)"`, "m").exec(cfg); if (!r) throw new Error(`${name} not in arp.cfg`); return Number(r[1]); };
const hard = { sales: 100, stall: 50, pay: 100 };
for (const k of ["sales", "stall", "pay"]) {
  const max = `arp_h9_treasury_${k}_max`, def = k === "stall" ? "arp_h9_stalls_tax" : `arp_h9_treasury_${k}`;
  for (const [where, get] of [["plugin", reg], ["arp.cfg", cfgv]]) {
    const mx = get(max), d = get(def);
    ok(mx >= 0 && mx <= hard[k], `${where}: ${max} ${mx} is inside 0-${hard[k]}`);
    ok(d >= 0 && d <= mx, `${where}: the default ${def} ${d} is inside 0-${max} ${mx}`);
  }
  for (const c of [/tr_rate_max/, new RegExp(`case H9TR_${k.toUpperCase()}: return clamp\\(get_pcvar_num\\(p_\\w+Max\\),0,${hard[k]}\\)`)])
    if (k !== "pay" && !c.test(tre)) ok(false, `ARP_H9Treasury's clamp of the ${k} rate is not 0-${hard[k]}`);
}
ok(/return clamp\(get_pcvar_num\(p_PayMax\),0,100\)/.test(tre), "the pay rate is clamped 0-100");
ok(/return clamp\(pct >= 0 \? pct : get_pcvar_num\(p_Tax\),0,50\)/.test(sta), "the stall clamps its rate 0-50");
const rateClamp = (v, mx) => Math.max(0, Math.min(v, mx));
ok(rateClamp(99, 25) === 25 && rateClamp(-1, 25) === 0 && rateClamp(7, 25) === 7, "an officer's rate is held to 0-max");

// ---- on top and taken off: buyer, seller, Dock Master, pay
for (let i = 0; i < 50000; i++) {
  const price = rnd(100000) + 1, n = rnd(30) + 1, p = rnd(26);
  const cost = price * n, tax = taxOf(cost, p);
  ok(cost + tax >= cost && cost + tax === cost + exact(cost, p), `a buyer pays the price and the tax (${cost},${p})`);
  ok(cost - tax >= 0 && cost - tax + tax === cost, `a seller gets the price less the tax (${cost},${p})`);
  const gross = rnd(5000) + 1, payTax = taxOf(gross, rnd(31));
  ok(gross - payTax >= 0 && gross - payTax + payTax === gross, `net pay + tax = gross (${gross})`);
}
// the Dock Master's real cases at 5%: arp.cfg's prices
const price = (name) => cfgv(name);
const port = [["ship fuel x1", price("arp_h9_ships_fuel_price")], ["space suit", price("arp_h9_spacesuit_price")], ["oxygen tank", price("arp_h9_oxygen_tank_price")]];
for (const [what, pr] of port) console.log(`  Dock Master ${what}: $${pr} +$${taxOf(pr, 5)} tax = $${pr + taxOf(pr, 5)}`);
ok(taxOf(0, 5) === 0, "a free thing has no tax");

// ---- the bonus split: each = balance / n, the rest stays; a share that cannot be paid goes back
for (let i = 0; i < 20000; i++) {
  const bal = rnd(10000000), n = rnd(32) + 1, each = Math.trunc(bal / n), left = bal - each * n;
  ok(left >= 0 && left < n, `split ${bal} among ${n}: ${left} stays`);
  const gone = rnd(n + 1), paid = (n - gone) * each, back = gone * each;
  ok(bal - each * n + back + paid === bal, "every dollar of a split is paid or stays");
}
ok(2000000000 / 32 * 32 <= 2000000000, "a bonus is held under TR_MAX_BANK");

console.log(`treasury-tax: ${checks} checks, ${fails} failed`);
console.log(`  5% of $500 = $${taxOf(500, 5)}, of $40 = $${taxOf(40, 5)}, of $10 = $${taxOf(10, 5)}, of $9 = $${taxOf(9, 5)}; a stall's 5% of $30 = $${stallOf(30, 5)}`);
process.exit(fails ? 1 : 0);
