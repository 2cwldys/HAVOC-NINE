// make-legacy-previews.mjs -- what Legacy Roleplay (docs\LEGACY_ROLEPLAY.txt) looks like: stock Apollo RP's menus, each as the text menu
// (arp_legacy_vgui 0, the default) and as the H9 panel (arp_legacy_vgui 1, a player on the H9 client), and the two server lists with a
// Legacy Roleplay server beside HAVOC 9's own Roleplay server.
//
//     node modelling/make-legacy-previews.mjs            writes modelling/out/legacy-preview/ (PNGs, and the JSON each was drawn from)
//
// Nothing in the menus is made up but the player's state (what he carries). Each menu is built the way its plugin builds it, from the
// pristine upstream source in the submodule ApolloRP (each format string is looked up there, and the script stops when one is not there any
// more): the paged menus (menu_create / menu_additem) as AMX Mod X's newmenus.cpp writes them for The Specialists, which has no coloured
// menus (Menu::GetTextString with m_AutoColors false), and as ApolloRP_VGui.inc's __arpvgui_page and __arpvgui_split page them for a
// panel; the text menus (show_menu) as they are, and as h9_vgui.inc's h9vgui_menu_from_text reads them into a panel's rows (the port is
// modelling/make-treasury-menus.mjs's, of the same include). The shop is the Chef of the submodule's ts_lobby npcs.ini, at its prices.
// The panels are drawn by tools/render_h9menu.py (reTS/cl_dll/vgui_H9Panel.cpp's CH9MenuPanel at 1920x1080); the text menus, the in-game
// browser and the web list by modelling/draw-legacy-previews.py. The browsers' rows are the labels the code sends: the game description
// ts_matchmode sets ("Legacy Roleplay" with h9_rp_legacy 1), the engine's h9p_keys row for it (engine-h9-presence.patch), the columns of
// mainui-h9-browser.patch, and havoc9.org's own servers page (drawn by Edge, when it is installed, from the real page with the rows
// below in place of /api/servers). The servers, their addresses (TEST-NET 203.0.113.0/24) and their players are made up.
import { readFileSync, writeFileSync, mkdirSync, mkdtempSync, existsSync, rmSync } from "node:fs";
import { heavyLock, userDir } from "../export-map/heavy.mjs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { spawnSync } from "node:child_process";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const upstream = join(root, "ApolloRP/base/addons/amxmodx");
const out = join(root, "modelling/out/legacy-preview");
const read = (p) => readFileSync(p, "latin1");
const sma = {};
const src = (name) => (sma[name] ??= read(join(upstream, "scripting", name)));
const vguiPatch = read(join(root, "H9ApolloRP/legacy/legacy-vgui.patch"));
const npcsIni = read(join(upstream, "configs/arp/maps/ts_lobby/npcs.ini"));

// ---- a string of a plugin, checked to be in its source as a literal; ^n becomes a new line
function F(file, lit) {
  if (!src(file).includes(`"${lit}"`)) throw new Error(`${file} has no "${lit}" any more: the preview is out of date`);
  return lit.replace(/\^n/g, "\n");
}
// a panel's name, checked to be the one legacy-vgui.patch gives the menu
function P(panel) {
  if (!vguiPatch.includes(`"${panel}"`)) throw new Error(`legacy-vgui.patch has no panel "${panel}" any more`);
  return panel;
}
// Pawn's format: %d %s
const pf = (fmt, ...args) => { let a = 0; return fmt.replace(/%([ds%])/g, (m, c) => (c === "%" ? "%" : String(args[a++]))); };

// ---- h9_vgui.inc: an AMX menu text into a panel's rows (modelling/make-treasury-menus.mjs's port)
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

// ---- a paged menu: items are { name, blank } (blank: menu_addblank(menu, 0) after it)
// for a panel, ApolloRP_VGui.inc's __arpvgui_page: seven items to a page, "<name> - $<price>" and "<name> x <count>" split
function split(name) {
  for (let i = name.length - 4; i > 0; i--) {
    if (name[i] !== " ") continue;
    if (name[i + 1] === "-" && name[i + 2] === " " && name[i + 3] === "$") return [ptrim(name.slice(0, Math.min(31, i))), ptrim(name.slice(i + 3)).slice(0, 31)];
    if (name[i + 1] === "x" && name[i + 2] === " " && name[i + 3] >= "0" && name[i + 3] <= "9") return [ptrim(name.slice(0, Math.min(31, i))), ptrim(name.slice(i + 1)).slice(0, 31)];
  }
  return [ptrim(name.slice(0, 31)), ""];
}
function pagedPanel(panel, title, items, page = 0) {
  const pages = Math.max(1, Math.ceil(items.length / 7));
  const def = { panel, title: pages > 1 ? `${title} ${page + 1}/${pages}` : title, keys: 1 << 9, rows: [] };
  for (let k = 0; k < 7 && page * 7 + k < items.length; k++) {
    const [label, detail] = split(items[page * 7 + k].name.slice(0, 63));
    def.rows.push({ key: k + 1, flags: 0, label, detail });
    def.keys |= 1 << k;
  }
  let flags = 4;
  if (page > 0) { def.rows.push({ key: 8, flags, label: "Back", detail: "" }); flags = 0; def.keys |= 1 << 7; }
  if (page < pages - 1) { def.rows.push({ key: 9, flags, label: "More", detail: "" }); flags = 0; def.keys |= 1 << 8; }
  def.rows.push({ key: 10, flags, label: "Exit", detail: "" });
  return def;
}
// for the text menu, AMX Mod X's Menu::GetTextString without colours (The Specialists is not in ColoredMenus' list), seven to a page
function pagedText(title, items, page = 0) {
  const per = 7, pages = Math.max(1, Math.ceil(items.length / per));
  let text = pages > 1 ? `${title} ${page + 1}/${pages}\n\n` : `${title}\n\n`;
  const start = page * per, end = Math.min(start + per, items.length);
  let option = 0, slots = 0;
  for (let i = start; i < end; i++) {
    option++;
    text += `${option === 10 ? 0 : option}. ${items[i].name}\n`;
    slots++;
    if (items[i].blank) { text += "\n"; slots++; }
  }
  for (let i = slots; i < per; i++) { text += "\n"; option++; }
  text += "\n";
  if (pages > 1) {
    option++;
    text += page > 0 ? `${option === 10 ? 0 : option}. Back\n` : "#. Back\n";
    option++;
    text += end < items.length ? `${option === 10 ? 0 : option}. More\n` : "#. More\n";
  } else option += 2;
  option++;
  text += `${option === 10 ? 0 : option}. Exit\n`;
  return text;
}

// ---- npcs.ini: a block by its name
function npcBlock(name) {
  const b = npcsIni.split(/\[END\]/).find((t) => t.includes(`name "${name}"`));
  if (!b) throw new Error(`ts_lobby's npcs.ini has no ${name}`);
  return { lines: (key) => [...b.matchAll(new RegExp(`^${key} "([^"]*)"`, "gm"))].map((m) => m[1]) };
}

const panels = [], texts = [];
const both = (file, note, text, panelDef) => {
  texts.push({ file: file + "_text", note: note + " As the text menu (arp_legacy_vgui 0).", text });
  panels.push({ file: file + "_panel", note: note + " As the H9 panel (arp_legacy_vgui 1).", def: panelDef });
};

// ============================================================ /menu (ARP_Core CmdMenu)
// No plugin of the stock set adds an item (ARP_AddMenuItem, in the Menu_Display event), so the client menu answers in the chat, both ways.
const C = "ARP_Core.sma", N = "ARP_NPCs.sma";
F(C, "say /menu");
for (const f of ["ARP_Commands.sma", "ARP_Config.sma", "ARP_HUD.sma", "ARP_HungerMod.sma", "ARP_Items.sma", "ARP_JailMod.sma", N, "ARP_RobMod.sma", "ARP_TalkArea.sma", "ARP_Zones.sma", "ARP_TS.sma"]) {
  if (/ARP_AddMenuItem\s*\(/.test(src(f))) throw new Error(`${f} adds a client menu item now: draw /menu as a menu`);
}
texts.push({ file: "menu_chat", note: "say /menu with the stock set: no plugin adds an item to the client menu, so it answers in the chat, with either setting. An owner's plugin adds items with ARP_AddMenuItem.", chat: F(C, "[ARP] There are no items in the menu.") });

// ============================================================ the shop: the Chef of ts_lobby (ARP_NPCs Edeka)
{
  F(N, "ARP Shop"); F(N, "* Rob"); F(N, "%s - $%d");
  const chef = npcBlock("Chef");
  const items = [];
  if (chef.lines("robprofile").length) items.push({ name: "* Rob", blank: true });
  for (const l of chef.lines("sell")) { const m = /^(\S+) (\d+)$/.exec(l); items.push({ name: pf("%s - $%d", m[1].replace(/_/g, " "), Number(m[2])) }); }
  const note = "The Chef of the submodule's ts_lobby npcs.ini (his sell lines, and * Rob for his robprofile), page 1 of 2.";
  both("shop", note, pagedText("ARP Shop", items, 0), pagedPanel(P("arpnpc.shop"), "ARP Shop", items, 0));
  both("shop_page2", "The Chef, page 2.", pagedText("ARP Shop", items, 1), pagedPanel(P("arpnpc.shop"), "ARP Shop", items, 1));
}

// ============================================================ the bank and the ATM (ARP_NPCs)
const ALL = 1023; // g_Keys: MENU_KEY_0 to MENU_KEY_9
{
  const bank = F(N, "ARP Bank^n^n1. Withdraw/Deposit^n2. Buy ATM Card ($10)^n3. Buy Debit Card ($100)^n4. Rob^n^n0. Exit");
  both("bank", "The banker (an NPC of type bank).", bank, menuFromText(bank, "", ALL, P("arpnpc.bank")));
  const atm = F(N, "ARP ATM^n^n1. Withdraw^n2. Deposit^n^n0. Exit");
  both("atm", "An ATM, to a player with an ATM card.", atm, menuFromText(atm, "", ALL, P("arpnpc.atm")));
  const fmt = F(N, "ARP ATM %s^n^n1. %s $10^n2. %s $20^n3. %s $50^n4. %s $100^n5. %s $250^n6. %s $500^n7. %s $1000^n^n0. Exit");
  const use = pf(fmt, ...Array(8).fill("Withdraw"));
  both("atm_withdraw", "The ATM's Withdraw.", use, menuFromText(use, "", ALL, P("arpnpc.atmuse")));
}

// ============================================================ the inventory: say /items (ARP_Core ShowItems) and an item's options
{
  F(C, "say /items"); F(C, "ARP Items"); F(C, "%s x %d");
  F("ARP_Items.sma", "ATM Card"); F("ARP_Items.sma", "Cigarette"); F("ARP_HungerMod.sma", "Soda"); F("ARP_HungerMod.sma", "Hamburger");
  const items = [["ATM Card", 1], ["Cigarette", 4], ["Soda", 2], ["Hamburger", 1]].map(([n, c]) => ({ name: pf("%s x %d", n, c) }));
  both("items", "say /items, to a player who carries an ATM card, cigarettes, soda and a hamburger.", pagedText("ARP Items", items, 0), pagedPanel(P("arpcore.items"), "ARP Items", items, 0));
  const opt = F(C, "ARP Item Options^n^n1. Use^n2. Give^n3. Examine^n4. Show^n5. Drop^n^n0. Exit");
  both("item_options", "An item picked in say /items.", opt, menuFromText(opt, "", ALL, P("arpcore.itemopt")));
}

// ============================================================ the server lists
// What each server sends: its game description (ts_matchmode refresh_gamedesc) and tsm_pres_mode (refresh_presence); what the engine and
// havoc9.org make of it. The labels are checked in the code that names them.
function need(file, lit) {
  const t = read(join(root, file));
  if (!t.includes(lit)) throw new Error(`${file} has no ${lit} any more: the preview is out of date`);
}
need("src/ts_matchmode.sma", '"Legacy Roleplay"');
need("xash3d-h9-patches/patches/engine-h9-presence.patch", '{ "legacy",      "Legacy Roleplay" }');
need("h9web/modules/presence/modes.js", '["legacy", "Legacy Roleplay"]');
need("h9web/modules/presence/preset.js", "legacyMode(row.mode)");
need("xash3d-h9-patches/patches/mainui-h9-browser.patch", 'gameList.SetupColumn( COLUMN_MODE, L( "Mode" ), 0.22f );');
const servers = [
  // HAVOC 9's own roleplay: an enrolled server on h9_tsrp_hive; havoc9.org's verdict rp, so the chain is whole (_h9srv's "r")
  { name: "HAVOC 9 | The Hive", address: "203.0.113.10:27015", map: "h9_tsrp_hive", mode: "Roleplay", auth: "rp", players: 14, max: 32, bots: 0, ping_ms: 38, kind: "xash" },
  // Legacy Roleplay on one of stock Apollo RP's own maps: the description says it, havoc9.org's verdict is mod, the chain broken
  { name: "Mecklenburg Legacy RP", address: "203.0.113.20:27015", map: "mecklenburgv5_a6", mode: "Legacy Roleplay", auth: "mod", players: 9, max: 24, bots: 0, ping_ms: 61, kind: "xash" },
  // and on a HAVOC 9 roleplay map: the description is read before the map's name, so it is Legacy Roleplay there too
  { name: "Old Town Legacy RP", address: "203.0.113.30:27015", map: "h9_tsrp_newbyzantium", mode: "Legacy Roleplay", auth: "mod", players: 3, max: 16, bots: 0, ping_ms: 74, kind: "xash" },
];

rmSync(out, { recursive: true, force: true });
mkdirSync(join(out, "panels"), { recursive: true });
mkdirSync(join(out, "text"), { recursive: true });
writeFileSync(join(out, "panels/menus.json"), JSON.stringify({ screen: [1920, 1080], menus: panels }, null, 1));
writeFileSync(join(out, "previews.json"), JSON.stringify({ texts, servers }, null, 1));
for (const m of panels) console.log(`${m.file.padEnd(22)} ${String(m.def.rows.length).padStart(2)} rows  ${m.def.title}`);

const run = (args) => { const r = spawnSync("python", args, { stdio: "inherit" }); if (r.status !== 0) process.exit(r.status ?? 1); };
run([join(root, "tools/render_h9menu.py"), join(out, "panels/menus.json"), join(out, "panels")]);
run([join(root, "modelling/draw-legacy-previews.py"), join(out, "previews.json"), out]);

// ---- havoc9.org's servers page, as it is, with the rows above for /api/servers: a copy of the page in a new private folder (mkdtemp under
// the user's own temp folder, heavy.mjs userDir), its links pointed back at havoc9.org/servers/ by a <base>, Edge's headless screenshot with
// a profile of its own in the same folder, and the folder removed. Edge is a heavy job: it takes the one heavy-job lock.
const edge = ["C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", "C:/Program Files/Microsoft/Edge/Application/msedge.exe"].find((p) => existsSync(p));
if (!edge) {
  console.log("Edge is not installed: the web list (browser-web.png) is not drawn");
} else {
  heavyLock("make-legacy-previews.mjs (Edge, the web list)");
  const html = read(join(root, "havoc9.org/servers/index.html"));
  if (!html.includes('<script src="./servers.js"></script>') || !html.includes("<head>")) throw new Error("havoc9.org/servers/index.html is not the page this draws");
  const rows = servers.map((s) => ({ ...s, online: true, requireAccount: false }));
  const stub = `<base href="${pathToFileURL(join(root, "havoc9.org/servers")).href}/"><script>window.fetch=function(u){var b=String(u).indexOf("/api/servers")>=0?{servers:${JSON.stringify(rows)}}:null;` +
    `return Promise.resolve({ok:!!b,status:b?200:404,json:function(){return Promise.resolve(b||{});}});};</script>`;
  const base = join(userDir(), "h9-legacy-preview");
  mkdirSync(base, { recursive: true, mode: 0o700 });
  const work = mkdtempSync(join(base, "web-"));
  try {
    const page = join(work, "servers.html");
    writeFileSync(page, html.replace("<head>", "<head>" + stub), { encoding: "latin1", flag: "wx" });
    const shot = join(out, "browser-web.png");
    const r = spawnSync(edge, ["--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", `--user-data-dir=${join(work, "edge")}`,
      "--no-first-run", "--window-size=1280,900", "--virtual-time-budget=4000", `--screenshot=${shot}`, pathToFileURL(page).href], { stdio: "inherit" });
    if (r.status !== 0 || !existsSync(shot)) throw new Error("Edge did not draw the web list");
    console.log("wrote browser-web.png");
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
}
