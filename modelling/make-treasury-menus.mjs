// make-treasury-menus.mjs -- mockups of the town treasury's menus and of the menus the taxes change (docs\ARP_TREASURY.txt), as an H9 game draws them.
//
//     node modelling/make-treasury-menus.mjs            writes modelling/out/treasury-preview/menus/*.png (and menus.json)
//
// Nothing here is drawn by hand. Each page is built the way its plugin builds it: the same format strings (each is looked up in its .sma, and the
// script stops when one is not there any more), the same menu helpers (menu_begin / menu_line / menu_gap / menu_row / menu_show of ARP_H9Treasury,
// ARP_H9Ships and ARP_H9Factions), the same paged menus (ApolloRP_VGui.inc's __arpvgui_page and __arpvgui_split, for ARP_NPCs and the core's /menu),
// the same parse of an AMX text menu into a panel's rows (h9_vgui.inc's h9vgui_menu_from_text and __h9vgui_line: the 31-character label and detail,
// the 16 rows, the wrap of a long line) and the credit sign of arp_h9_credits 1 (ApolloRP_Credits.inc). The prices are npcs.ini's and arp.cfg's; the
// tax is h9_tax_of at the default 5 per cent. Only the game's state is made up: who holds which town, the balances, who is on.
//
// The panels are then drawn by tools/render_h9menu.py the way reTS/cl_dll/vgui_H9Panel.cpp lays out and paints a CH9MenuPanel at 1920x1080.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { spawnSync } from "node:child_process";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const amxx = join(root, "H9ApolloRP/base/addons/amxmodx");
const out = join(root, "modelling/out/treasury-preview/menus");
const read = (p) => readFileSync(p, "latin1");
const sma = {};
const src = (name) => (sma[name] ??= read(join(amxx, "scripting", name)));
const cfg = read(join(amxx, "configs/arp/arp.cfg"));
const npcsIni = read(join(amxx, "configs/arp/maps/h9_tsrp_hive/npcs.ini"));

// ---- a format string of a plugin, checked to be in its source as a literal; ^n becomes a new line
function F(file, lit) {
  if (!src(file).includes(`"${lit}"`)) throw new Error(`${file} has no "${lit}" any more: the mockup is out of date`);
  return lit.replace(/\^n/g, "\n");
}
// Pawn's format: %d %i %s %.Ns %%
function pf(fmt, ...args) {
  let a = 0;
  return fmt.replace(/%(\.(\d+))?([dis%])/g, (m, _p, prec, c) => {
    if (c === "%") return "%";
    const v = args[a++];
    if (c === "s") return prec ? String(v).slice(0, Number(prec)) : String(v);
    return String(Math.trunc(v));
  });
}
const cvar = (name) => { const m = new RegExp(`^${name} "([^"]*)"`, "m").exec(cfg); if (!m) throw new Error(`${name} is not in arp.cfg`); return Number(m[1]); };

// ---- the tax: h9_tax_of of ApolloRP_H9Treasury.inc (tools/treasury-tax.mjs checks it)
const taxOf = (amount, pct) => (amount < 1 || pct < 1 ? 0 : Math.trunc(amount / 100) * Math.min(pct, 100) + Math.trunc(((amount % 100) * Math.min(pct, 100) + 50) / 100));
const SALES = cvar("arp_h9_treasury_sales"), STALL = cvar("arp_h9_stalls_tax"), PAY = cvar("arp_h9_treasury_pay");
const MAX = { sales: cvar("arp_h9_treasury_sales_max"), stall: cvar("arp_h9_treasury_stall_max"), pay: cvar("arp_h9_treasury_pay_max") };

// ---- the credit sign: a "$" a digit (or a minus and a digit) follows is the byte 0xA2 in a panel's text (arp_credit_convert, utf8 false)
const CREDITS = cvar("arp_h9_credits") === 1;
const credit = (t) => (CREDITS ? t.replace(/\$(?=-?\d)/g, "¢") : t);

// ---- h9_vgui.inc: an AMX menu text into a panel's rows
const MAX_ROWS = 16;
function cut(text, most) {
  if (text.length <= most) return text.length;
  for (let i = most; i > Math.trunc(most / 2); i--) if (text[i] === " ") return i;
  return most;
}
const ptrim = (s) => s.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, "");
function menuFromText(text, title, keys, panel) {
  const def = { panel, title, keys, rows: [] };
  const row = (key, flags, label, detail = "") => { if (def.rows.length < MAX_ROWS) def.rows.push({ key: Math.max(0, Math.min(key, 10)), flags, label: label.slice(0, 31), detail: detail.slice(0, 31) }); };
  let colour = "w", gap = false, titled = title !== "", spare = MAX_ROWS;
  for (const l of text.split("\n")) if (l.replace(/\\./g, "").replace(/ /g, "") !== "") spare--;
  for (const line of text.split("\n")) {
    let i = 0;
    while (line[i] === " " || (line[i] === "\\" && i + 1 < line.length)) {
      if (line[i] === "\\") { if (line[i + 1] !== "R") colour = line[i + 1]; i += 2; } else i++;
    }
    const start = colour;
    let plain = "", detailAt = -1;
    for (let j = i; j < line.length; j++) {
      if (line[j] === "\\" && j + 1 < line.length) {
        const code = line[j + 1];
        if (code === "d" && detailAt < 0 && plain.length > 0) detailAt = plain.length;
        if (code !== "R") colour = code;
        j++;
        continue;
      }
      plain += line[j];
    }
    plain = ptrim(plain);
    if (plain === "") { if (def.rows.length > 0) gap = true; continue; }
    if (plain[0] >= "0" && plain[0] <= "9" && plain[1] === ".") {
      let key = plain.charCodeAt(0) - 48;
      if (key === 0) key = 10;
      let flags = start === "d" ? 1 : start === "r" ? 2 : 0;
      if (gap) { flags |= 4; gap = false; }
      let body = 2;
      while (plain[body] === " ") body++;
      let split = -1;
      if (detailAt > body) split = detailAt;
      else { const k = plain.slice(body).indexOf("  "); if (k > 0) split = body + k; }
      let label, detail;
      if (split > body) { label = plain.slice(body, body + Math.min(31, split - body)); detail = ptrim(plain.slice(split)).slice(0, 31); }
      else { const c = cut(plain.slice(body), 31); label = plain.slice(body, body + c); detail = ptrim(plain.slice(body + c)).slice(0, 31); }
      row(key, flags, ptrim(label), detail);
      continue;
    }
    if (!titled && def.rows.length === 0) { def.title = plain; titled = true; continue; }
    let flags = start === "d" ? 1 : 0;
    if (gap) { flags |= 4; gap = false; }
    let at = 0;
    for (;;) {
      const c = cut(plain.slice(at), 31);
      row(0, flags, ptrim(plain.slice(at, at + c)));
      at += c;
      while (plain[at] === " ") at++;
      if (at >= plain.length || spare < 1) break;
      spare--;
      flags &= ~4;
    }
  }
  return def;
}

// ---- the menu helpers of ARP_H9Treasury, ARP_H9Ships and ARP_H9Factions (the same code in each), and arpvgui_show_menu
class TextMenu {
  constructor(file, head) {
    this.file = file;
    this.text = pf(F(file, "\\y%s^n"), head);
    this.keys = 0;
    this.n = 0;
  }
  line(fmt, ...a) { this.text += pf(F(this.file, "\\w%s^n"), pf(F(this.file, fmt), ...a)); return this; }
  gap() { this.text += "\n"; return this; }
  row(on, fmt, ...a) {
    if (this.n >= 9) return this;
    const k = this.n++, t = pf(F(this.file, fmt), ...a);
    if (on) this.keys |= 1 << k;
    this.text += on ? pf(F(this.file, "\\y%d. \\w%s^n"), k + 1, t) : pf(F(this.file, "\\d%d. %s^n"), k + 1, t);
    return this;
  }
  show(panel, title) {
    this.keys |= 1 << 9;
    this.text += F(this.file, "^n\\y0. \\wClose");
    return menuFromText(credit(this.text), title, this.keys, panel);
  }
}

// ---- a paged menu (ApolloRP_VGui.inc): seven items to a page, "<name> - $<price>" drawn as the name and the price
function split(name) {
  for (let i = name.length - 4; i > 0; i--) {
    if (name[i] !== " ") continue;
    if (name[i + 1] === "-" && name[i + 2] === " " && (name[i + 3] === "$" || name[i + 3] === "¢")) return [ptrim(name.slice(0, Math.min(31, i))), ptrim(name.slice(i + 3)).slice(0, 31)];
    if (name[i + 1] === "x" && name[i + 2] === " " && name[i + 3] >= "0" && name[i + 3] <= "9") return [ptrim(name.slice(0, Math.min(31, i))), ptrim(name.slice(i + 1)).slice(0, 31)];
  }
  return [ptrim(name.slice(0, 31)), ""];
}
function paged(panel, title, items, page = 0) {
  const pages = Math.max(1, Math.ceil(items.length / 7));
  const def = { panel, title: pages > 1 ? `${title} ${page + 1}/${pages}` : title, keys: 1 << 9, rows: [] };
  for (let k = 0; k < 7 && page * 7 + k < items.length; k++) {
    let name = items[page * 7 + k].slice(0, 63);
    const off = name.startsWith("\\d");
    const [label, detail] = split(off ? name.slice(2) : name);
    def.rows.push({ key: k + 1, flags: off ? 16 : 0, label, detail: credit(detail) });
    if (!off) def.keys |= 1 << k;
  }
  let flags = 4;
  if (page > 0) { def.rows.push({ key: 8, flags, label: "Back", detail: "" }); flags = 0; def.keys |= 1 << 7; }
  if (page < pages - 1) { def.rows.push({ key: 9, flags, label: "More", detail: "" }); flags = 0; def.keys |= 1 << 8; }
  def.rows.push({ key: 10, flags, label: "Exit", detail: "" });
  return def;
}

// ---- npcs.ini: a block by its name (every character a regular expression gives a meaning, the backslash too, is escaped)
const reEscape = (s) => s.replace(/[\\^$.*+?()[\]{}|\/-]/g, "\\$&");
function npcBlock(name) {
  const blocks = npcsIni.split(/\[END\]/);
  const b = blocks.find((t) => new RegExp(`^name "${reEscape(name)}"`, "m").test(t));
  if (!b) throw new Error(`npcs.ini has no ${name}`);
  const lines = (key) => [...b.matchAll(new RegExp(`^${key} "([^"]*)"`, "gm"))].map((m) => m[1]);
  return { block: b, lines };
}
const itemName = (s) => s.replace(/_/g, " ");

const menus = [];
const add = (file, note, def) => { menus.push({ file, note, def }); };

// =========================================================================================== the console (ARP_H9Treasury)
const T = "ARP_H9Treasury.sma";
const sides = { msr: "Middle Sea Republic", wolves: "Iron Wolves" };

function pageMain({ town, holder, faction, bal, cap, here, rights }) {
  const title = pf(F(T, "%s Treasury"), town);
  const m = new TextMenu(T, title);
  if (bal >= 0) m.line("Balance: $%d", bal); else m.line("Balance: not known now");
  m.line("Held by: %s", holder);
  if (cap === town) m.line("Capital: yes"); else if (cap) m.line("Capital: %s", cap); else m.line("Capital: none, so no pay tax");
  m.line("Tax: sales %d%%, stall %d%%, pay %d%%", SALES, STALL, PAY);
  m.gap();
  m.row(bal > 0, "Withdraw");
  m.row(true, "Deposit");
  m.row(here > 0 && bal > 0, "Pay a bonus  %d here", here);
  if (!faction) m.row(false, "Faction bank  factions only");
  else if (!rights) m.row(false, "Faction bank  not your rank");
  else m.row(true, "Faction bank");
  if (cap === town) m.row(false, "Our capital  this town"); else m.row(true, "Make this our capital");
  m.row(true, "Tax rates");
  m.row(true, "Ledger");
  return m.show("arptreas.main", "");
}
function pageMoney(out, bal, bank) {
  const most = out ? bal : bank;
  const m = new TextMenu(T, out ? "Withdraw" : "Deposit");
  F(T, "Withdraw"); F(T, "Deposit");
  m.line("Treasury: $%d", bal).line("Your bank: $%d", bank).gap();
  for (const s of [100, 1000, 10000]) m.row(s <= most, "$%d", s);
  m.row(most > 0, "All  $%d", Math.max(most, 0));
  m.row(true, "Type an amount");
  m.row(true, "Back");
  return m.show(out ? "arptreas.out" : "arptreas.in", "");
}
function pageBonus(holder, n, bal) {
  const m = new TextMenu(T, F(T, "Pay a bonus"));
  m.line("To %s here: %d", holder, n).line("Treasury: $%d", bal).gap();
  for (const e of [100, 500, 1000]) m.row(n > 0 && e * n <= bal, "$%d each  $%d", e, e * n);
  m.row(n > 0 && Math.trunc(bal / Math.max(n, 1)) > 0, "Split it all  $%d each", n > 0 ? Math.trunc(bal / n) : 0);
  m.row(n > 0, "Type an amount each");
  m.row(true, "Back");
  return m.show("arptreas.bonus", "");
}
function pageFac(title, bal, fbank) {
  const m = new TextMenu(T, F(T, "Faction bank"));
  m.line("Treasury: $%d", bal).line("%.20s: $%d", title, fbank).gap();
  m.row(bal >= 1000, "Into the faction bank  $%d", 1000);
  m.row(bal > 0, "Into the faction bank  all");
  m.row(true, "Into it: type an amount");
  m.row(fbank >= 1000, "Out of the faction bank  $%d", 1000);
  m.row(fbank > 0, "Out of the faction bank  all");
  m.row(true, "Out of it: type an amount");
  m.row(true, "Back");
  return m.show("arptreas.fac", "");
}
function pageRates(holder, cap, atConsole) {
  const m = new TextMenu(T, F(T, "Tax rates"));
  m.line("%s", holder).line("Sales: added at the salesmen").line("Stall: taken off stall sales").line("Pay: off pay, to the capital").gap();
  const names = ["Sales tax", "Stall tax", "Pay tax"], rates = [SALES, STALL, PAY], most = [MAX.sales, MAX.stall, MAX.pay];
  for (let k = 0; k < 3; k++) { F(T, names[k]); m.row(true, "%s  %d%% (0-%d)", names[k], rates[k], most[k]); }
  m.row(true, "Capital  %s", cap || "none");
  if (atConsole) m.row(true, "Back");
  return m.show("arptreas.rates", "");
}
function pageCaps(held, cap, here) {
  const m = new TextMenu(T, F(T, "The capital"));
  m.line("Pay tax goes to the capital.").line("Now: %s", cap || F(T, "none (no pay tax)")).gap();
  for (const town of held) {
    if (town === cap) m.row(false, "%s  capital", town);
    else if (town === here) m.row(true, "%s  this town", town);
    else m.row(true, "%s", town);
  }
  m.row(!!cap, "No capital  no pay tax");
  m.row(true, "Back");
  return m.show("arptreas.capital", "");
}

// The Middle Sea Republic holds Paradise City and Alexandria; Alexandria is its capital. Six of its people are on. An officer at Paradise City's console.
const msr = { town: "Paradise City", holder: sides.msr, faction: false, bal: 48250, cap: "Alexandria", here: 6, rights: true };
add("treasury_main", "The console of Paradise City, held by the Middle Sea Republic (capital Alexandria). A side has no faction bank: that row is dim.", pageMain(msr));
add("treasury_withdraw", "Withdraw: into the officer's own bank ($12400 in it).", pageMoney(true, msr.bal, 12400));
add("treasury_deposit", "Deposit: from his bank into the treasury.", pageMoney(false, msr.bal, 12400));
add("treasury_bonus", "A bonus to the six of the Middle Sea Republic who are on: so much each, or the treasury split.", pageBonus(sides.msr, 6, msr.bal));
add("treasury_rates", "Tax rates (also from /menu, without Back): the defaults of arp.cfg and each one's most.", pageRates(sides.msr, msr.cap, true));
add("treasury_capital", "The capital: the towns the side holds. Pay tax goes to it; no capital, no pay tax.", pageCaps(["Alexandria", "Paradise City"], msr.cap, msr.town));
// a player-made faction, the Iron Wolves, holds Xenon City, its capital; its leader at the console
const wolves = { town: "Xenon City", holder: sides.wolves, faction: true, bal: 9120, cap: "Xenon City", here: 3, rights: true };
add("treasury_main_faction", "The console of Xenon City, held by a player-made faction (the Iron Wolves): Faction bank is open to its leader.", pageMain(wolves));
add("treasury_faction_bank", "Faction bank: the treasury to and from the faction's own bank.", pageFac(sides.wolves, wolves.bal, 15200));

// the refusal, in the message lines of the ARP HUD (ARP_ClientPrint, arp_hud4_type 2): drawn here as rows without keys
{
  const text = pf(F(T, "Only the officers of %s, who hold %s, can open the treasury."), "the Middle Sea Republic", "Paradise City");
  const rows = [];
  for (let at = 0; at < text.length;) { const c = cut(text.slice(at), 31); rows.push({ key: 0, flags: 0, label: ptrim(text.slice(at, at + c)), detail: "" }); at += c; while (text[at] === " ") at++; }
  add("treasury_refused", "Anybody else who presses E on the console (ARP_ClientPrint: the ARP HUD's message lines, here in the panel's look).", { panel: "message", title: "", keys: 0, rows, plain: true });
}

// =========================================================================================== the salesmen (ARP_NPCs)
const N = "ARP_NPCs.sma";
const taxTitle = (base) => (SALES > 0 ? pf(F(N, "%s - %d%% tax"), base, SALES) : base);
const buyRow = (name, price, mark = "") => { const t = taxOf(price, SALES); return t > 0 ? pf(F(N, "%s - $%d +$%d tax%s"), name, price, t, mark) : pf(F(N, "%s - $%d%s"), name, price, mark); };
const sellText = (pay) => { const t = taxOf(pay, SALES); return t > 0 ? pf(F(N, "$%d ($%d after tax)"), pay, pay - t) : pf(F(N, "$%d"), pay); };

// Gear Guys Arms Dealer (Paradise City, property h9_pc_gear_guys): the gun shop's first menu, a text menu, then its Permitted guns, a paged menu
{
  const g = npcBlock("Gear Guys Arms Dealer");
  const guns = g.lines("addgun").map((l) => { const m = /^(\S+) (\d+) (\d)$/.exec(l); return { name: itemName(m[1]), price: Number(m[2]), kind: Number(m[3]) }; });
  const title = taxTitle(F(N, "ARP Gunshop"));
  let text = pf(F(N, "%s^n^n"), title), keys = 1 << 9, num = 0;
  ["Permitted", "Restricted", "Licenses"].forEach((mode, c) => { F(N, mode); text += pf(F(N, "%d. %s^n"), ++num, mode); keys |= 1 << c; });
  text += pf(F(N, "%d. %s^n"), 4, pf(F(N, "Sell (%d)"), 1)); keys |= 1 << 3;
  text += F(N, "^n0. Exit");
  add("salesman_gunshop", "Gear Guys Arms Dealer, Paradise City: the gun shop's first menu, its title with the town's sales tax.", menuFromText(credit(text), "", keys, "arpnpc.gunshop"));
  const permitted = guns.filter((x) => x.kind === 0).map((x) => buyRow(x.name, x.price));
  add("salesman_buy", `Gear Guys Arms Dealer: Permitted, page 1 (npcs.ini's prices; each row the price and its ${SALES}% tax on top).`, paged("arpnpc.gunbuy", title, permitted, 0));
}
// the Mineral Trader (the spaceport; no property, so the tax is the nearest console's town, Paradise City): he only buys, so his first menu is Sell
{
  const t = npcBlock("Mineral Trader");
  const buys = t.lines("buy").map((l) => { const m = /^(\S+) (\d+)$/.exec(l); return { name: itemName(m[1]), pay: Number(m[2]) }; });
  const carries = { "Quartz Crystal": 3, "Iron Ore": 12, "Copper Ore": 5, Coal: 8 };
  const rows = [];
  let rest = 0;
  for (const b of buys) {
    const have = carries[b.name] || 0;
    if (have > 0) rows.push(pf(F(N, "%.22s (%d) - %s%s"), b.name, have, sellText(b.pay), ""));
    else rest++;
  }
  if (rest) rows.push(pf(F(N, "* What else is bought here (%d)"), rest));
  add("salesman_sell", "The Mineral Trader (npcs.ini's prices), to a miner with 3 quartz, 12 iron ore, 5 copper ore and 8 coal: what each brings, and after the tax.", paged("arpnpc.sell", taxTitle(F(N, "ARP Sell")), rows, 0));
  const iron = buys.find((b) => b.name === "Iron Ore"), have = 12;
  const counts = [1, 5, have];
  const amount = counts.map((n) => pf(F(N, "%s%d - %s"), n === have && have > 1 ? "All " : "", n, sellText(iron.pay * n)));
  add("salesman_sell_amount", "How many: 12 iron ore at the Mineral Trader.", paged("arpnpc.sellnum", pf(F(N, "Sell %s"), "Iron Ore"), amount, 0));
}

// =========================================================================================== the Dock Master (ARP_H9Ships)
const S = "ARP_H9Ships.sma";
{
  const priceText = (price, after) => { const t = taxOf(price, SALES); return t > 0 ? pf(F(S, "$%d +$%d tax%s"), price, t, after) : pf(F(S, "$%d%s"), price, after); };
  const title = SALES > 0 ? pf(F(S, "Buy - %d%% tax"), SALES) : F(S, "Buy");
  const m = new TextMenu(S, title);
  m.gap();
  m.row(true, "Ship fuel  %s", priceText(cvar("arp_h9_ships_fuel_price"), SALES > 0 ? "" : F(S, " a canister")));
  m.row(true, "Space suit  %s", priceText(cvar("arp_h9_spacesuit_price"), ""));
  m.row(true, "Oxygen tank  %s", priceText(cvar("arp_h9_oxygen_tank_price"), ""));
  m.row(true, "Mining laser  %s", priceText(cvar("arp_h9_ships_laser_price"), ""));
  m.row(true, "Mining cells  %s", priceText(cvar("arp_h9_ships_cells_price"), SALES > 0 ? "" : F(S, " a pack")));
  m.gap();
  m.row(true, "Back");
  add("dockmaster_buy", "The Dock Master's Buy page (arp.cfg's prices), the tax to Paradise City on top.", m.show("arpship.buy", ""));
  const fuel = cvar("arp_h9_ships_fuel_price");
  const q = new TextMenu(S, "Ship fuel");
  q.line("A canister holds %d and costs $%d.", cvar("arp_h9_ships_fuel_unit"), fuel);
  q.line("%d%% sales tax to %s on top.", SALES, "Paradise City");
  q.gap();
  for (const c of [1, 5, 10, 20]) q.row(true, "%d canister%s  %s", c, c === 1 ? "" : "s", priceText(c * fuel, ""));
  q.row(true, "Back");
  add("dockmaster_fuel", "How many canisters of fuel, each count with its tax.", q.show("arpship.qty", ""));
}

// =========================================================================================== the faction's menu and /menu
const FA = "ARP_H9Factions.sma";
{
  const m = new TextMenu(FA, sides.wolves);
  m.line("You are %s.", "Leader").line("Members: %d, here now: %d", 12, 3).line("Bank: $%d (at any bank or ATM)", 15200);
  m.line("Pay tax %d%% to %s", PAY, wolves.cap).gap();
  m.row(true, "Members").row(true, "Invite somebody").row(true, "Ranks").row(true, "Shown on plaques: %s", "yes");
  m.row(true, "Relations").row(true, "End the faction").row(true, "Town taxes and treasury").row(true, "All factions");
  add("faction_menu", "The faction's menu (/faction, for a player without the faction window): its pay tax and capital, which every member pays whatever his job, and the new row for the leader and the ranks with the town right.", m.show("faction", "Faction"));
}
{
  // ARP_H9Menu's entries, then ARP_H9Ranks' (an officer of the Middle Sea Republic, which holds a town), ARP_H9Factions', ARP_H9Central's, ARP_H9Tags', in plugins.ini's order
  const R = "ARP_H9Ranks.sma";
  F(R, "Promote and demote"); F(R, "Town taxes and treasury"); F("ARP_Core.sma", "ARP Client Menu");
  const items = ["Inventory", "My money and job", "Jobs on this map", "HUD options", "Commands", "Promote and demote", "Town taxes and treasury", "Factions", "Character select", "Squad"];
  add("client_menu_officer", "/menu of an officer of the Middle Sea Republic: \"Town taxes and treasury\" after \"Promote and demote\" (it opens Tax rates).", paged("arpcore.client", "ARP Client Menu", items, 0));
}

mkdirSync(out, { recursive: true });
writeFileSync(join(out, "menus.json"), JSON.stringify({ screen: [1920, 1080], menus }, null, 1));
for (const m of menus) {
  const r = m.def.rows;
  const over = r.filter((x) => x.label.length > 31 || x.detail.length > 31).length;
  console.log(`${m.file.padEnd(24)} ${String(r.length).padStart(2)} rows  ${m.def.title}${over ? "  (cut)" : ""}`);
}
const py = spawnSync("python", [join(root, "tools/render_h9menu.py"), join(out, "menus.json"), out], { stdio: "inherit" });
process.exit(py.status ?? 1);
