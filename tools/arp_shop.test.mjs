// The shop window's server part (ARP_NPCs, docs\ARP_H9_ADDITIONS.txt 2.8c), run from the compiled plugin with a made-up town: tools\amxvm.mjs.
//
//   node --test tools/arp_shop.test.mjs            ARP_AMXX names another ARP_NPCs.amxx
// The last test holds the text menus against the plugin from before the window, and is skipped without one. Git has it (f9ae743f is the last commit without the window):
//   git show f9ae743f:H9XASH/ts/addons/amxmodx/plugins/ARP_NPCs.amxx > old.amxx       (in Git Bash or cmd: Windows PowerShell's ">" spoils the file)
//   ARP_AMXX_OLD=old.amxx node --test tools/arp_shop.test.mjs                          (PowerShell: $env:ARP_AMXX_OLD = "old.amxx"; node --test tools/arp_shop.test.mjs)
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { Plugin, natives, format } from "./amxvm.mjs";

const root = new URL("../", import.meta.url), NEW = process.env.ARP_AMXX ?? new URL("H9XASH/ts/addons/amxmodx/plugins/ARP_NPCs.amxx", root), OLD = process.env.ARP_AMXX_OLD;
const ITEMS = [null, ["Soda", 300], ["Hamburger", 400], ["Large Backpack", 2000], ["Special Ammo", 20, "ammo_special#0"], ["Permitted", 0], ["Restricted", 0], ["Glock 18", 900], ["AK47", 4000], ["Iron Ore", 1000], ["Zippo Lighter", 50], ["Cloning Insurance", 0], ["Electronic Lockpick", 100], ["Fine Colt M4A1", 3000, "gun_m4#8f3a21bc-30"], ["Colt M4A1", 3000]];
const ID = Object.fromEntries(ITEMS.map((x, i) => [x?.[0], i]));
const INI = `
name "General Store"
type "shop"
model "m"
origin "0 0 0"
robprofile "Shop"
sell "Soda 10"
sell "Hamburger 70"
sell "Large_Backpack 2500"
sell "ammo_special#0 40 30"
sell "Cloning_Insurance 5"
buy "Iron_Ore 12"
buy "Soda 9"
buy "Colt_M4A1 1000"
[END]
name "Kiosk"
type "shop"
model "m"
origin "0 0 0"
sell "Soda 11"
[END]
name "Doc"
type "doctor"
model "m"
origin "0 0 0"
heal "50"
sell "Soda 12"
implants "1"
[END]
name "Guns"
type "gunshop"
model "m"
origin "0 0 0"
addgun "Glock_18 600 0"
addgun "AK47 2100 1"
addgun "Permitted 500 2"
addgun "Restricted 900 2"
[END]
`.split("\n").map((l) => l + "\n");
const SHOP = 60, KIOSK = 61, DOC = 62, GUNS = 63;

function town(file, { window = 1, key = "1", tax = 5, market = 1, money = 1000, things = {}, cells = 1000, inv = 1, panels = 1, pack = 2500, ore = 12 } = {}) {
  const ini = INI.map((l) => l.replace("Backpack 2500", `Backpack ${pack}`).replace("Iron_Ore 12", `Iron_Ore ${ore}`));
  const w = { money, bank: 0, have: { ...things }, chat: [], sent: [], near: true, alive: 1, now: 100, health: 40, menus: [], town: 0, profit: 0, tax, tasks: [], console: [], refuse: "", events: [], cells };
  const cv = { arp_h9_shop_window: window, arp_h9_inv_window: inv, arp_h9_vgui: panels, arp_h9_shopbuy: 1, arp_h9_market: market, arp_h9_implant_price: 300 }, name = [], fmt = (vm, f, a) => format(vm, f, a);
  const cvar = (n) => name[n - 1], arrays = [];
  let line = 0, msg = null, fn = null, pushed = [], ent = SHOP, argv = [];
  const fits = (item, n) => Math.min(n, Math.max(0, w.cells - Object.values(w.have).reduce((a, b) => a + b, 0)));
  const calls = {
    H9Treasury_SalesTax: (vm, [, , town]) => { vm.setStr(town, "nb"); return tax; }, H9Treasury_Credit: (vm, [, n]) => { w.town += n; return 1; }, H9Carry_Weight: (vm, [item, n]) => ITEMS[item][1] * n, H9Carry_Cut: () => 0,
    H9_WeaponOfItem: (vm, [i]) => (i === ID["Fine Colt M4A1"] ? 5 : 0), H9_WeaponKin: (vm, [i]) => i, H9_WeaponItem: (vm, [i]) => (i ? ID["Colt M4A1"] : 0),
    H9Wanted_PayOffCost: () => w.bounty ?? 0, H9Wanted_PayOff: () => { w.events.push("payoff"); w.money -= w.bounty; w.bounty = 0; return 1; }, H9Mech_DealerPrice: () => -1, H9Mech_DealerOffer: () => -1, H9Writ_Refused: () => 0,
  };
  const table = {
    ...natives, random_float: (vm, a, b) => b,
    register_cvar: (vm, n, v) => { name.push(vm.str(n)); cv[vm.str(n)] ??= vm.str(v); return name.length; }, get_cvar_pointer: (vm, n) => name.indexOf(vm.str(n)) + 1,
    get_pcvar_num: (vm, p) => (p ? parseInt(cv[cvar(p)], 10) || 0 : 0), get_pcvar_float: (vm, p) => vm.c(parseFloat(cv[cvar(p)]) || 0), get_pcvar_string: (vm, p, to, len) => vm.setStr(to, String(cv[cvar(p)] ?? ""), len), get_cvar_num: (vm, n) => parseInt(cv[vm.str(n)], 10) || 0,
    ArrayCreate: (vm, size) => arrays.push({ size, rows: [] }), ArraySize: (vm, a) => arrays[a - 1].rows.length, ArrayPushArray: (vm, a, from) => arrays[a - 1].rows.push(Array.from({ length: arrays[a - 1].size }, (_, i) => vm.get(from + i * 4))) - 1,
    ArrayGetCell: (vm, a, i, k) => arrays[a - 1].rows[i][k], ArraySetCell: (vm, a, i, v, k) => { arrays[a - 1].rows[i][k] = v; }, ArrayGetArray: (vm, a, i, to) => arrays[a - 1].rows[i].forEach((v, k) => vm.set(to + k * 4, v)), ArraySetArray: (vm, a, i, from) => { arrays[a - 1].rows[i] = arrays[a - 1].rows[i].map((_, k) => vm.get(from + k * 4)); },
    ARP_FileOpen: () => 1, feof: () => +(line >= ini.length), fgets: (vm, f, to, len) => vm.setStr(to, ini[line++], len), file_exists: () => 1, ARP_RegisterNpc: () => ent++,
    ARP_ValidItemId: (vm, i) => +(i > 0 && i < ITEMS.length), ARP_GetItemName: (vm, i, to, len) => vm.setStr(to, ITEMS[i][0], len), ARP_GetItemKey: (vm, i, to, len) => vm.setStr(to, ITEMS[i][2] ?? "", len),
    ARP_ItemByKey: (vm, k) => ITEMS.findIndex((x) => x?.[2] === vm.str(k)), ARP_FindItemId: (vm, want, to, n) => { const s = vm.str(want).toLowerCase(), f = ITEMS.flatMap((x, i) => (x && x[0].toLowerCase().includes(s) ? [i] : [])); f.slice(0, n).forEach((v, i) => vm.set(to + i * 4, v)); return f.length; },
    ARP_GetUserWallet: () => w.money, ARP_SetUserWallet: (vm, id, v) => { w.money = v; return 1; }, ARP_GetUserItemNum: (vm, id, i) => w.have[i] ?? 0, ARP_SetUserItemNum: (vm, id, i, n) => { if (!w.stuck) w.have[i] = n; return 1; },
    ARP_InvRoom: (vm, id, i, n) => fits(i, n), ARP_NpcDistance: () => +w.near, ARP_H9AtSalesman: () => +w.near, get_distance_f: (vm) => vm.c(w.near ? 10 : 5000), ARP_ValidProperty: () => 1, ARP_PropertyGetProfit: () => w.profit, ARP_PropertySetProfit: (vm, p, v) => { w.profit = v; },
    is_valid_ent: () => 1, pev_valid: () => 1, ARP_IsNpc: () => 1, is_user_alive: () => w.alive, is_user_connected: () => 1, get_gametime: (vm) => vm.c(w.now), get_user_health: () => w.health, get_systime: () => 5, get_maxplayers: () => 32,
    entity_get_string: (vm, e, k, to, len) => vm.setStr(to, ["General Store", "Kiosk", "Doc", "Guns"][e - SHOP], len),
    get_user_info: (vm, id, k, to, len) => vm.setStr(to, vm.str(k) === "_h9shop" ? key : "", len),
    client_print: (vm, id, kind, f, ...a) => { w.chat.push(fmt(vm, f, a)); }, ARP_CallEvent: (vm, n, data) => { w.events.push(vm.str(n) + (vm.str(n) === "NPC_Tells" ? vm.get(data + 8) : "")); return 0; }, server_cmd: (vm, f, ...a) => { w.console.push(fmt(vm, f, a)); }, cvar_exists: () => 1, get_cvar_string: (vm, n, to, len) => vm.setStr(to, w.doctor ? w.doctor(w.console.at(-1) ?? "") : w.refuse || "0", len),
    is_plugin_loaded: () => 3, get_plugin: (vm, ...a) => vm.setStr(a[9], "running", vm.get(a[10]) || 15), callfunc_begin: (vm, f) => { fn = calls[vm.str(f)]; pushed = []; return fn ? 1 : -1; }, callfunc_push_int: (vm, v) => { pushed.push(v); }, callfunc_push_array: (vm, a) => { pushed.push(a); }, callfunc_push_str: (vm, a) => { pushed.push(a); }, callfunc_end: (vm) => fn(vm, pushed),
    engfunc: (vm, what, ...a) => { if (a.length === 2) { w.reg = (w.reg ?? 64) + 1; (w.msgs ??= {})[w.reg] = vm.str(a[0]); return w.reg; } msg = { name: w.msgs[vm.get(a[1])], b: [] }; return 0; },
    write_byte: (vm, v) => { assert.ok(v >= 0 && v < 256, `byte ${v}`); msg?.b.push(["b", v]); }, write_short: (vm, v) => { assert.ok(v > -32769 && v < 32768, `short ${v}`); msg?.b.push(["s", v]); }, write_long: (vm, v) => { msg?.b.push(["l", v]); }, write_string: (vm, a) => { msg?.b.push(["z", vm.str(a)]); },
    message_end: () => { const size = msg.b.reduce((n, [k, v]) => n + (k === "b" ? 1 : k === "s" ? 2 : k === "l" ? 4 : v.length + 1), 0); assert.ok(size <= 188, `${size} bytes`); w.sent.push({ name: msg.name, b: msg.b.map((x) => x[1]) }); msg = null; },
    set_task: (vm, t, f) => { w.tasks.push(vm.str(f)); }, remove_task: () => { w.tasks = w.tasks.filter((t) => t !== "ShopTick"); return 1; }, module_exists: () => 1,
    menu_create: (vm, t) => { w.menus.push({ title: vm.str(t), rows: [] }); return w.menus.length; }, menu_additem: (vm, m, s, i) => { w.menus[m - 1].rows.push([vm.str(s), vm.str(i)]); }, menu_items: (vm, m) => w.menus[m - 1].rows.length,
    menu_item_getinfo: (vm, m, i, access, info, len) => { vm.setStr(info, w.menus[m - 1].rows[i][1], len); return 1; }, show_menu: (vm, id, keys, text) => { w.menus.push({ title: vm.str(text), rows: [] }); },
    read_argv: (vm, n, to, len) => vm.setStr(to, argv[n] ?? "", len), read_argc: () => argv.length,
  };
  const p = new Plugin(file, table);
  p.call("plugin_init"); p.call("ARP_Init"); w.tasks = []; w.chat = [];
  p.call("MktTick");
  Object.assign(w, { p, cv, say: (...a) => { argv = ["h9shop", ...a.map(String)]; w.sent = []; w.now += w.step ?? 0.3; p.call("CmdShopWindow", 1); return w; }, menu: (h, i) => p.call(h, 1, w.menus.length, i), tick: () => { w.sent = []; p.call("ShopTick", 42001); return w; } });
  return w;
}
/** H9Shop's messages as the client reads them. */
function read(w) {
  const s = { goods: [], offers: [], extras: null };
  for (const { name, b } of w.sent.filter((m) => m.name === "H9Shop")) {
    const [op, ...r] = b;
    if (op === 1) { const [version, kind, flags, tax, money, who] = r; Object.assign(s, { open: { version, kind, flags, tax, money, who } }); }
    if (op === 2) { if (!r[0]) s.goods = []; for (let i = 3; i < r.length; i += 6) s.goods.push({ item: r[i], flags: r[i + 1], price: r[i + 2], pieces: r[i + 3], weight: r[i + 4], name: r[i + 5] }); s.rows = r[2]; }
    if (op === 3) { if (!r[0]) s.offers = []; for (let i = 3; i < r.length; i += 4) s.offers.push({ item: r[i], have: r[i + 1], pay: r[i + 2], flags: r[i + 3] }); }
    if (op === 4) { s.extras = []; for (let i = 1; i < r.length; i += 3) s.extras.push(r.slice(i, i + 3)); }
    if (op === 5) s.answer = { ok: r[0], money: r[1], text: r[2] };
    if (op === 6) s.closed = true;
    if (op === 7) s.quote = { sell: r[0], what: r[1], n: r[2], sum: r[3], most: r[4] };
    if (op === 8) s.money = r[0];
    if (op === 9) s.clinic = { on: r[0], fee: r[1] };
  }
  return s;
}
const there = fs.existsSync(NEW) && fs.readFileSync(NEW).includes ? true : false, opts = { skip: !there && "ARP_NPCs.amxx is not here" };
const open = (o, ent = SHOP, handle = "EdekaHandle") => { const w = town(NEW, o); w.p.call(handle, 1, ent); return w; };

test("a game with the window gets the shop in it, every other one its text menu", opts, () => {
  const s = read(open({ things: { [ID.Soda]: 3 } }));
  assert.deepEqual(s.open, { version: 1, kind: 0, flags: 1, tax: 5, money: 1000, who: "General Store" });
  assert.deepEqual(s.goods.map((g) => [g.name, g.price, g.pieces, g.weight]), [["Soda", 11, 1, 30], ["Hamburger", 74, 1, 40], ["Large Backpack", 2625, 1, 200], ["Special Ammo", 42, 30, 60], ["Cloning Insurance", 262500, 1, 0]]);
  assert.deepEqual(s.offers, [{ item: ID.Soda, have: 3, pay: 9, flags: 0 }]);
  assert.deepEqual(s.extras, [[1, 0, "Rob"]]);
  for (const o of [{ key: "" }, { window: 0 }, { inv: 0 }, { panels: 0 }]) { const w = open(o); assert.equal(w.sent.length, 0); assert.equal(w.menus.length, 1); }
});

test("a quote is what the purchases cost one after the other, and the most is what money and room allow", opts, () => {
  const w = open({ market: 1, money: 500 }), q = read(w.say("quote", "buy", 1, 5)).quote;
  let sum = 0;
  for (let i = 0; i < 5; i++) { const cost = Math.floor(70 * Math.min(1.4, 1 + i * 0.01) + 0.5); sum += cost + Math.floor((cost * 5 + 50) / 100); }
  assert.deepEqual(q, { sell: 0, what: 1, n: 5, sum, most: 6 });
  assert.equal(read(open({ money: 5000, cells: 65 }).say("quote", "buy", 3, 1)).quote.most, 2, "bundles of 30 in 65 cells");
  const one = open({ money: 500 }), five = open({ money: 500 });
  let paid = 0;
  for (let i = 0; i < 5; i++) { const m = one.money; one.say("buy", 1, 1, 9999); paid += m - one.money; }
  five.say("buy", 1, 5, sum);
  assert.deepEqual([paid, five.money, five.have[ID.Hamburger], five.town], [sum, 500 - sum, 5, 20]);
});

test("a purchase moves the money and the things, and says so", opts, () => {
  const w = open(), s = read(w.say("buy", 3, 2, 84 + 2));
  assert.equal(w.have[ID["Special Ammo"]], 60);
  assert.deepEqual([s.answer.ok, s.answer.text, s.answer.money], [1, "You have bought 60 Special Ammo.", w.money]);
  assert.equal(w.chat.at(-1), "[ARP] You have bought 60 Special Ammo.");
  assert.ok(s.goods.length === 5, "the prices come again");
});

test("what an order may not do", opts, () => {
  const no = (o, order, text, ent, handle) => { const w = open(o, ent, handle), was = [w.money, JSON.stringify(w.have)], s = read(w.say(...order)); assert.deepEqual([w.money, JSON.stringify(w.have)], was, order.join(" ")); assert.equal(s.answer?.ok, 0, order.join(" ")); if (text) assert.equal(s.answer.text, text); };
  no({}, ["buy", 2, 1, 9999], "You don't have enough money for that item.");
  no({}, ["buy", 1, 1, 73], "The price has just changed.");
  no({ cells: 20 }, ["buy", 3, 1, 9999], "Your inventory is full.");
  no({}, ["buy", 5, 1, 9999], "That is not sold here."); no({}, ["buy", 250, 1, 9999], "That is not sold here.");
  no({}, ["buy", 0, 101, 99999999], "That is not sold here."); no({}, ["buy", 0, 0, 10]); no({}, ["buy", 0, -5, 10]); no({}, ["buy", -1, 1, 10]); no({}, ["buy", "1x", 1, 10]); no({}, ["buy", 0, 4294967297, 10]);
  no({ things: { [ID["Iron Ore"]]: 3 } }, ["sell", ID["Iron Ore"], 4, 1], "You do not have that many any more.");
  no({ things: { [ID["Iron Ore"]]: 3 } }, ["sell", ID["Iron Ore"], 1, 12], "The price has just changed.");
  no({ things: { [ID["Zippo Lighter"]]: 3 } }, ["sell", ID["Zippo Lighter"], 1, 0], "That is not bought here.");
  no({}, ["sell", 9999, 1, 0], "That is not bought here."); no({}, ["sell", 0, 1, 0]);
  no({ money: 900000 }, ["buy", 4, 2, 99999999], "One policy is all you can hold."); no({ money: 900000, things: { [ID["Cloning Insurance"]]: 1 } }, ["buy", 4, 1, 99999999]);
  no({ money: 90000 }, ["buy", 0, 1, 90000], "You do not have a Permitted license.", GUNS, "GunshopHandle");
  for (const n of [0, -1, -2147483648, 101, 1000, 32768, 65536, 2147483647, 2147483648, 4294967296, 999999999, "1e3", "0x10", "", " "]) { no({ money: 900000 }, ["buy", 0, n, 999999999]); no({ things: { [ID["Iron Ore"]]: 5 } }, ["sell", ID["Iron Ore"], n, 0]); }
  no({ money: 950000000, market: 0, pack: 500000000, tax: 0 }, ["buy", 2, 3, 999999999]); no({ money: 2000000000, market: 0, pack: 500000000 }, ["buy", 2, 100, 999999999]);
  no({ money: 950000000, market: 0, pack: 1000000001 }, ["buy", 2, 1, 999999999]); no({ money: 2000000000, pack: 2100000000 }, ["buy", 2, 1, 999999999]);
  no({ things: { [ID["Iron Ore"]]: 1000 }, ore: 5000000 }, ["sell", ID["Iron Ore"], 1000, 0], "This cannot be sold right now.");
  no({ things: { [ID["Iron Ore"]]: 10 }, money: 1999999950 }, ["sell", ID["Iron Ore"], 10, 0], "This cannot be sold right now.");
  no({}, ["extra", 2]); no({}, ["extra", 99]); no({}, ["dance"]);
});

test("who has walked away, died or closed the window orders nothing more", opts, () => {
  for (const f of [(w) => { w.near = false; }, (w) => { w.alive = 0; }]) {
    const w = open(); f(w);
    assert.ok(read(w.say("buy", 0, 1, 99)).closed); assert.equal(w.money, 1000); assert.deepEqual(w.tasks, []);
    w.near = true; w.alive = 1; w.say("buy", 0, 1, 99); assert.equal(w.money, 1000);
    const t = open(); f(t); assert.ok(read(t.tick()).closed);
  }
  const w = open(); w.say("close"); w.say("buy", 0, 1, 99); assert.equal(w.money, 1000);
});

test("one press is one order, and ten commands a second are the most", opts, () => {
  const w = open(); w.step = 0; w.now += 1;
  w.say("buy", 0, 1, 99); w.say("buy", 0, 1, 99); assert.equal(w.have[ID.Soda], 1);
  let answers = 0;
  for (let i = 0; i < 40; i++) { w.now += 0.01; const s = read(w.say("quote", "buy", 0, 1)); answers += s.quote ? 1 : 0; }
  assert.ok(answers <= 9, `${answers}`);
});

test("a sale: the lists, the sum after the tax, the worn and the rolled weapon", opts, () => {
  const w = open({ things: { [ID["Iron Ore"]]: 34, [ID["Fine Colt M4A1"]]: 1 } }), s = read(w), ore = s.offers.find((o) => o.item === ID["Iron Ore"]);
  assert.deepEqual([ore.have, ore.pay], [34, 11]);
  assert.ok(s.offers.some((o) => o.item === ID["Fine Colt M4A1"] && o.flags & 16));
  const q = read(w.say("quote", "sell", ID["Iron Ore"], 34)).quote, a = read(w.say("sell", ID["Iron Ore"], 34, q.sum));
  assert.equal(w.money, 1000 + q.sum); assert.equal(q.most, 34); assert.equal(w.have[ID["Iron Ore"]], 0); assert.equal(a.answer.ok, 1);
  assert.match(a.answer.text, /^You have sold 34 Iron Ore for \$\d+: \$\d+ after \$\d+ tax\.$/);
  assert.ok(!a.offers.some((o) => o.item === ID["Iron Ore"]));
  const g = read(w.say("quote", "sell", ID["Fine Colt M4A1"], 1)).quote; w.say("sell", ID["Fine Colt M4A1"], 1, g.sum); assert.equal(w.have[ID["Fine Colt M4A1"]], 0);
  const stuck = open({ things: { [ID.Soda]: 1 } }); stuck.stuck = true; assert.equal(read(stuck.say("sell", ID.Soda, 1, 0)).answer.text, "This cannot be sold right now."); assert.equal(stuck.money, 1000);
});

test("the gunshop's three lists, with and without the licences", opts, () => {
  const w = open({ money: 9000 }, GUNS, "GunshopHandle"), s = read(w);
  assert.deepEqual(s.goods.map((g) => [g.name, g.flags & 3, !!(g.flags & 16)]), [["Glock 18", 1, true], ["AK47", 2, true], ["Permitted", 3, false], ["Restricted", 3, false]]);
  assert.equal(s.open.kind, 2);
  const after = read(w.say("buy", 2, 1, 525)); assert.equal(after.answer.ok, 1); assert.ok(!(after.goods[0].flags & 16), "the licence opens the list");
  w.say("buy", 0, 1, 9000); assert.equal(w.have[ID["Glock 18"]], 1);
  assert.equal(read(w.say("quote", "buy", 1, 1)).quote.most, 0);
});

test("the doctor's and the dealer's other rows", opts, () => {
  const w = open({}, DOC, "DoctorHandle"), s = read(w);
  assert.deepEqual([s.open.kind, s.open.flags, s.extras], [1, 0, [[2, 50, "Heal Me"], [4, 300, "Implants"]]]);
  const h = read(w.say("extra", 2)); assert.equal(h.answer.text, "You are now being healed."); assert.equal(w.money, 950); assert.equal(h.answer.ok, 1);
  assert.ok(read(w.say("extra", 4)).closed); assert.equal(w.money, 650); assert.ok(w.console.some((c) => c === "arp_h9_gear_window 1 1"));
  const poor = open({ money: 1 }, DOC, "DoctorHandle"); assert.equal(read(poor.say("extra", 2)).answer.ok, 0); assert.ok(!read(poor.say("extra", 4)).closed);
  const rob = open(); assert.ok(read(rob.say("extra", 1)).closed); assert.ok(rob.events.includes("Rob_Begin"));
  const b = town(NEW, {}); b.bounty = 400; b.p.call("EdekaHandle", 1, KIOSK);
  assert.deepEqual(read(b).extras, [[5, 400, "Pay off your bounties"]]); assert.deepEqual(read(b.say("extra", 5)).extras, []); assert.equal(b.money, 600);
});

test("the doctor's own window for implants: paid when it is done, and only then", opts, () => {
  const visit = (o, says) => { const w = open({ key: "2", ...o }, DOC, "DoctorHandle"); w.doctor = (c) => (c.includes("_open") ? says?.open ?? "3" : c.includes(" close") ? "0" : says?.order ?? "0 Smart Link is installed in your arms."); return w; };
  const w = visit(), up = read(w.say("extra", 4));
  assert.deepEqual(up.clinic, { on: 1, fee: 300 }); assert.ok(!up.closed); assert.equal(w.money, 1000, "looking is free");
  const done = read(w.say("install", 14, 2, 3, 300)); assert.equal(w.money, 700); assert.equal(done.answer.ok, 1); assert.match(done.answer.text, /installed in your arms\. You paid \$300\.$/);
  assert.ok(w.console.includes("msscript_implant_clinic 1 install 14 2 3"));
  w.say("remove", 2, 14); assert.equal(w.money, 700, "taking out is free"); assert.ok(w.console.includes("msscript_implant_clinic 1 remove 2 14"));
  assert.equal(read(w.say("goods")).clinic.on, 0); w.say("install", 14, 2, 3, 300); assert.equal(w.money, 700, "not without the window");
  const none = visit({}, { open: "1 You have no implants." }), no = read(none.say("extra", 4)); assert.equal(no.answer.text, "You have no implants."); assert.equal(no.answer.ok, 0); assert.equal(none.money, 1000); assert.ok(!no.clinic);
  const bad = visit({}, { order: "1 That is not there any more." }); bad.say("extra", 4); assert.equal(read(bad.say("install", 14, 2, 3, 300)).answer.ok, 0); assert.equal(bad.money, 1000);
  const poor = visit({ money: 200 }); poor.say("extra", 4); poor.say("install", 14, 2, 3, 300); assert.equal(poor.money, 200); assert.ok(!poor.console.some((c) => c.includes("install")));
  const dearer = visit(); dearer.say("extra", 4); dearer.say("install", 14, 2, 3, 299); assert.equal(dearer.money, 1000);
  const gone = visit(); gone.say("extra", 4); gone.near = false; gone.say("install", 14, 2, 3, 300); assert.equal(gone.money, 1000);
});

test("a window that stands open hears of what changes, and of nothing else", opts, () => {
  const w = open(); assert.equal(w.tick().sent.length, 0);
  w.money += 500; assert.equal(read(w.tick()).money, 1500);
  w.have[ID["Iron Ore"]] = 2; assert.equal(read(w.tick()).offers.length, 1);
  w.p.call("CmdMktStep"); w.tick();
});

test("the text menus do what they did", { skip: (!there || !OLD) && "no plugin to compare with (ARP_AMXX_OLD)" }, () => {
  const run = (file, seed) => {
    let r = seed;
    const rnd = (n) => (r = (Math.imul(r, 1103515245) + 12345) >>> 0, (r >>> 8) % n);
    const w = town(file, { key: "", money: 200 + rnd(6000), tax: [0, 5, 13][rnd(3)], cells: 5 + rnd(150), things: { [ID.Soda]: rnd(9), [ID["Iron Ore"]]: rnd(40), [ID["Fine Colt M4A1"]]: rnd(2), [ID.Permitted]: rnd(2), [ID.Restricted]: rnd(2) } }), log = [];
    for (let i = 0; i < 30; i++) {
      const [h, e] = [["EdekaHandle", SHOP], ["EdekaHandle", KIOSK], ["DoctorHandle", DOC], ["GunshopHandle", GUNS]][rnd(4)];
      w.p.call(h, 1, e);
      const pick = rnd(6), rows = () => w.menus.at(-1).rows.length;
      if (h === "GunshopHandle") { w.p.call("GunshopMenuHandle", 1, rnd(4)); if (rows()) w.menu("GunshopUseMenuHandle", rnd(rows())); }
      else if (h === "DoctorHandle") w.menu("DoctorMenuHandle", rnd(rows()));
      else if (e === KIOSK) w.menu("EdekaMenuHandle", rnd(rows()));
      else { w.menu("ShopFrontHandle", rnd(3)); const m = w.menus.at(-1); if (m.title.startsWith("ARP Sell") && rows()) { w.menu("SellMenuHandle", rnd(rows())); if (rows()) w.menu("SellAmountHandle", rnd(rows())); } else if (m.title.startsWith("ARP Shop") && rows() > 3) w.menu("EdekaMenuHandle", rnd(rows())); }
      if (pick === 0) w.near = !w.near;
      log.push([w.money, JSON.stringify(w.have), w.profit, w.menus.at(-1), w.chat.at(-1), w.events.at(-1)]);
    }
    return { log, chat: w.chat, events: w.events };
  };
  let bought = 0;
  for (let seed = 1; seed <= 200; seed++) { const a = run(OLD, seed), b = run(NEW, seed); assert.deepEqual(b, a, `seed ${seed}`); bought += a.chat.filter((c) => /bought|sold|purchased/.test(c)).length; }
  assert.ok(bought > 500, `${bought}`);
});
