// arp.js -- HAVOC 9's central roleplay store for Apollo RP: characters, their money, the containers they keep items
// in, and the central admins. One store for every HAVOC 9 server: a character is the same on all of them.
// docs\ARP_CENTRAL.txt is the guide.
//
// Who may use it: a server havoc9.org authenticates (preset.js's verdict "ok", or "rp" on a roleplay map: enrolled, its
// key live, reporting, running the official preset, not opted out with h9_authenticated 0), on a map of the central lists
// (arpmaps.js): a call from any other map answers 403 not_authenticated with reason "map". Every server is in by
// default; an operator who does not want it sets the plugin's cvar arp_h9_central 0, and the server keeps its own local
// ARP database. Every call below is a signed server call (serverauth.js: the server's key, a time within
// clockSkewSeconds, a one-time nonce) about a player the server has in game now (presence's report) whose game proved
// its player id (presence's id proof, or the web client's relay). An account banned H9-wide is refused.
//
//   POST /api/presence/arp/characters  { id }                         the account's characters
//   POST /api/presence/arp/create      { id, slot, name, gender }      a new character, with an inventory and a bank
//   POST /api/presence/arp/delete      { id, slot, name }              the name typed again; never while another server holds it
//   POST /api/presence/arp/claim       { id, slot, space }             lease it to this server, and load it; space: its map is open space (arpspace.js); unsafeExit: see the lease
//   POST /api/presence/arp/renew       {}                              keep this server's leases of its players alive
//   POST /api/presence/arp/save        { id, slot, rev, money, bank, data, adventure, containers: [{ id, rev, items, keep, cells }], pending }
//   POST /api/presence/arp/release     { id, slot, save, clean }       save (when given), then end the lease; clean: how the player left (the lease, below)
//   POST /api/presence/arp/move        { id, from, to, item, num, fromRev, toRev }   between two containers, whole or not at all
//   POST /api/presence/arp/admin       { id }                          the account's central admin flags
//   POST /api/presence/arp/commit, /ships/...                          several characters and ships in one step (arpships.js); a ship flies to another server (arptravel.js)
//   POST /api/presence/arp/space/..., /my/...                          a ship in open space, guests, and boarding from the game's menu (arpspace.js)
//   POST /api/presence/arp/benches, /benches/set                       the crafting benches on a map (arpbenches.js)
//   POST /api/presence/arp/stalls, /stalls/set                         the market stalls on a map and what is for sale in them (arpstalls.js)
//   POST /api/presence/arp/graves                                      which characters are dead for good (arpdeaths.js)
// and for H9's site admins on the site:
//   GET    /api/presence/arp/admins
//   PUT    /api/presence/arp/admins/:username   { flags }
//   DELETE /api/presence/arp/admins/:username
//   GET    /api/presence/arp/log?account=<username>&action=<action>&character=<id>&since=<time>&until=<time>&limit=<n>
//   GET    /api/presence/arp/servers                    each server's last hour of created money and items, and blocks
//   PUT    /api/presence/arp/servers/:server            { blocked, reason }
//   GET    /api/presence/arp/settings                   the settings in force, and where each comes from
//   PUT    /api/presence/arp/settings                   { settings }: arp-settings.json, in force at once
//   GET, PUT, DELETE /api/presence/arp/maps...          the maps on which it is open (arpmaps.js)
//   GET, PUT, DELETE /api/presence/arp/bars...          accounts barred from the Republic or the Insurrection (arpbars.js)
// and H9's site admins' live edits (the site, tools\central_debug):
//   GET    /api/presence/arp/admin/characters?q=<text>        characters whose account or name has the text in it
//   GET    /api/presence/arp/admin/characters/:id             one character: containers, items, lease, its log
//   PUT    /api/presence/arp/admin/characters/:id             { rev, money?, bank?, data?, name? }
//   PUT    /api/presence/arp/admin/containers/:id/items       { rev, item, num }   num 0 takes the item out
//   POST   /api/presence/arp/admin/characters/:id/release     end the lease, whichever server holds it
//   DELETE /api/presence/arp/admin/characters/:id             { name }   the name typed again; never while leased
//   and arpadmin.js (factions, ships), arpdeaths.js (the dead), arpcheck.js (faults and their repair, the tables, a character as it was)
// An admin edit names the rev it read and bumps the character's rev (an item edit the container's as well), so the
// server that holds the character gets 409 conflict on its next save and never writes the old values over the edit.
// Every one is in the audit log and in arp_log as "admin_edit", with the admin and the before and after.
//
// The lease. One server holds a character at a time, so two servers never have it loaded at once (the duplication a
// shared store without locks leaves open). A claim takes a free lease, an expired one, or one this server holds already
// (a map change); another server's live lease answers 409 elsewhere, with that server and the seconds left. The lease
// lasts leaseSeconds from the claim and from each renew, which the plugin sends every renewSeconds for all its players;
// a server that dies lets its leases run out: from then on others may claim, and until one does this server may still write. Going to another server is a release on the first and a claim on the
// second: the claim waits for the release, so the second server always loads the last save. One character of an
// account is in play at a time.
//
// How the last session ended (unsafe_exit). A release (here, or a part of a commit in arpships.js) may say clean: true when the
// player left the clean way (the server's logout countdown, the character screen, or an ordinary disconnect on a server with no
// countdown), false when he did not (he timed out, or quit without the countdown). false marks the character, true takes the mark
// off, and a release without clean (a kick, an older server) leaves the mark as it is. A renew that finds a character still leased
// to its server, its player no longer in game there, on the same map it was claimed on (arpmaps.js's stay), notes that the server
// went on without him; a release, or his being in game there again, takes the note off. Once that lease has run out, the next claim
// counts it as a mark. A server that stopped (shut down, crashed, changed the map) notes nobody, but for its host: the host of a local game
// (claim body host: true) is held (host_held 1) from his claim until a release that says how he left (clean true or false); the next
// claim that is not a map change's reload (body reload: true) counts the hold as a mark, so closing his own game is told although the
// game took its release down with it. A save of his that is no release may say hold false, while leaving is safe (aboard a ship, on
// his way through a gate, at the end of the logout countdown), and true again (arpships.js). The next claim answers
// unsafeExit: true for a marked character, unless it came by ship or followed its leader (the game moved it), and clears the mark:
// it is told once.
//
// The rev. A character counts its saves; a save names the rev it read, and another rev answers 409 conflict with what is
// there now and writes nothing. Each container has its own rev, for the same reason: a move between two containers and
// a save of one of them never undo each other.
//
// What a server does not know stays. Not every server, and not every map of a server, has every item, job or plugin. A
// save's data is laid over the data there is: a key it names is set, a key it gives as null is taken out, a key it
// leaves out stays. A container's items are replaced, except the names in its keep: the items the server has no such
// item for, which stay as they are here whatever the server says of them.
//
// Where the items lie. A container's cells ([[cell, item, count], ...], cell 0 to 255, one stack to a cell) say on which
// cell of the game's window each stack lies (ARP_H9Vault's bank storage, arp_h9_vault_cells). They only place the items:
// the counts are its items, and the game puts back what the cells and the counts agree on. A save that names cells
// replaces them (null takes them out), keeps only those of the items the container has after it, and bumps no rev; a
// save without them leaves them as they are. A claim gives them with the container when it has any.
//
// The adventure. A character is one person on roleplay and on adventure maps: data.adventure is its adventure part, set
// by a save's adventure { save, level, gold, gender, title, map, worn, held, look }: the adventure plugin's own character file
// as base64 (msscript's, at most adventureMax characters), and a summary the character screens show (look: the player
// model the character wore in the world, which its figure there wears; "" when not known). The list of characters has
// the summary, only a claim has the file. data's own "adventure" key is never taken from a save's data.
//
// What a server says is checked, never just believed: money is a whole number from 0 to moneyMax, bank too or a debt as large, an item is
// 1 to 48 printable ASCII characters, a count is 1 to itemMax, a container holds at most itemKinds kinds, data is a JSON
// object of at most dataMax bytes, a save names only the character's own containers, a move only containers of
// characters this server holds (or shared ones, with no character). Every save, move, claim and release is logged
// (arp_log) with the money before and after and the items that changed; H9's site admins read the log on the site.
//
// Guards against a server that lies. A server's operator controls its machine, so the plugin's word is never the last
// one: every save's net change of money (wallet and bank) and of items is added to arp_flow, and a server whose saves
// together create more than serverMoneyPerHour (the adventure's gold is counted with it), serverItemsPerHour or
// serverLevelsPerHour (the adventure levels its players gain) in the last hour has the save refused (409 limit)
// and is flagged in the audit log for H9's site admins. Money that moves between players (a trade, a sale) is a loss to
// one and a gain to another and nets to nothing; salaries and play stay far under the cap. A site admin can block a
// server outright (PUT /api/presence/arp/servers/:server { blocked, reason }): its calls answer 403 blocked. Its key can
// be revoked as any other (bin/presence-key.js, or the ENROLLED SERVERS page). The log keeps every save's before and
// after, so what a server did can be traced and put right.
//
// Settings. ARP_DEFAULTS below, under moduleSettings.presence.arp, under <dataDir>/modules/presence/arp-settings.json:
// the file is read live (arpsettings.js), so a change of slots, caps or lease times needs no restart. Raising slots
// shows more empty slots at once; lowering it makes no new characters above it but keeps every character there is.
// piecepayCap is no limit of this service: the claim and every renew send it to the servers, whose ARP_H9Central puts it into
// arp_h9_piecepay_cap, the most a character earns by work in a payday's time on every server together (docs\ARP_FACTORY_PAY.txt).
//
// Central admins. arp_admins holds the accounts with ARP admin rights on every central server, and their flags (ARP's
// own access letters, or "*" for all); H9's site admins have "*". A central server asks /admin instead of trusting its
// local admins file: its plugin turns the local ARP admin commands off for everyone the central table does not name.
// Every renew names the rights of who plays there ("admins": [[member, flags]]), so a change counts within a minute.
// Permanent death passes them by (arpdeaths.js).

import path from "node:path";
import { cleanText } from "./modes.js";
import { ArpSettingsFile, ARP_SETTINGS_FILE, SLOT_LIMIT } from "./arpsettings.js";
import { createArpFactions } from "./arpfactions.js";
import { createArpBenches } from "./arpbenches.js";
import { createArpStalls } from "./arpstalls.js";
import { createArpShips } from "./arpships.js";
import { createArpTravel } from "./arptravel.js";
import { createArpSquads } from "./arpsquads.js";
import { createArpSpace } from "./arpspace.js";
import { createArpFollow } from "./arpfollow.js";
import { createArpAdmin } from "./arpadmin.js";
import { createArpDeaths } from "./arpdeaths.js";
import { createArpCheck } from "./arpcheck.js";
import { createArpMaps } from "./arpmaps.js";
import { createArpBars } from "./arpbars.js";

const ITEM = /^[\x20-\x7e]{1,48}$/;
const NAME = /^[\x20-\x7e]{1,32}$/;
const FLAGS = /^(\*|[a-z]{1,26})$/;
const AUTHENTIC = ["ok", "rp"];
const BASE64 = /^[A-Za-z0-9+/]+={0,2}$/;
const ADV_TEXT = { title: 40, map: 32, worn: 64, held: 256, look: 31 }; // the adventure summary's texts, and their longest
const LOOK = /^[A-Za-z0-9_-]*$/; // a player model's name (models/player/<name>/<name>.mdl), or nothing

export const ARP_DEFAULTS = Object.freeze({
  slots: 4, // characters per account, 1 to 8
  leaseSeconds: 180, // a lease lasts this long from its claim and each renew
  renewSeconds: 60, // how often the plugin is told to renew
  moneyMax: 1e12,
  itemMax: 1000000,
  itemKinds: 256,
  dataMax: 32768,
  adventureMax: 16384, // the adventure's character file, in base64 characters
  logDays: 90, // the log keeps this many days
  serverMoneyPerHour: 5000000, // the most money (wallet and bank) one server's saves may create in an hour; 0: no cap
  serverItemsPerHour: 5000, // the most items one server's saves may create in an hour; 0: no cap
  serverLevelsPerHour: 500, // the most adventure levels one server's players may gain in an hour; 0: no cap
  // the same for a game that a player runs on his own PC (Create Game)
  ownMoneyPerHour: 500000,
  ownItemsPerHour: 1000,
  ownLevelsPerHour: 100,
  // permanent death (arpdeaths.js)
  ck: 1, // 1: a character that dies is deleted (0: off, in tools\central_debug, The dead)
  ckClaimHours: 24, // how long the crew of its ship can claim the ship, before it is removed
  benchOwn: 1, // crafting benches of each kind of one account on one map (arpbenches.js)
  benchMap: 48, // and on a map in all
  stallOwn: 1, // market stalls of one character, on every map together (arpstalls.js)
  stallMap: 24, // and on a map in all
  mapList: 1, // 1: only on the maps of the central lists (arpmaps.js); 0: on every map
  piecepayCap: 2500, // the most a character earns by work in a payday's time, on every server together (ARP_H9PiecePay); 0: no limit
});

export function arpSettings(raw = {}) {
  const s = { ...ARP_DEFAULTS };
  for (const k of Object.keys(ARP_DEFAULTS)) if (Number.isFinite(raw[k]) && raw[k] >= 0) s[k] = raw[k];
  s.slots = Math.max(1, Math.min(8, Math.floor(s.slots)));
  s.ck = s.ck === 1 ? 1 : 0;
  s.mapList = s.mapList === 0 ? 0 : 1;
  s.ckClaimHours = Math.max(1, Math.floor(s.ckClaimHours));
  s.piecepayCap = Math.min(100000, Math.floor(s.piecepayCap));
  if (s.renewSeconds * 2 > s.leaseSeconds) s.renewSeconds = Math.floor(s.leaseSeconds / 3);
  return s;
}

const whole = (v, max) => Number.isSafeInteger(v) && v >= 0 && v <= max;
const owing = (v, max) => Number.isSafeInteger(v) && v >= -max && v <= max; // a bank account can be in debt (a fine)
const iso = (t) => new Date(t * 1000).toISOString().replace(/\.\d+Z$/, "Z");

export function createArp(deps) {
  const { db, router, auth, accounts, serverAuth, enrollment, community, preset, limit, ipKey, log, now } = deps;
  const { HttpError } = deps.http;
  const tx = deps.transaction;
  const audit = deps.audit && typeof deps.audit.record === "function" ? deps.audit : null;
  // the settings in force: moduleSettings.presence.arp over ARP_DEFAULTS, and arp-settings.json over both, read live
  // (arpsettings.js). s is one object the file's changes are copied into, so every reader sees them at once.
  const s = {};
  const live = new ArpSettingsFile(deps.dataDir ? path.join(deps.dataDir, ARP_SETTINGS_FILE) : null,
    { base: arpSettings((deps.settings && deps.settings.arp) || {}), target: s, log });
  live.refresh();
  const serverName = deps.serverName || ((key) => key);
  const listenOwner = enrollment.listenOwner; // the account that runs this game on its own PC, or 0

  const q = {
    list: db.prepare("SELECT * FROM arp_characters WHERE account_id = ? ORDER BY slot"),
    bySlot: db.prepare("SELECT * FROM arp_characters WHERE account_id = ? AND slot = ?"),
    byId: db.prepare("SELECT * FROM arp_characters WHERE id = ?"),
    add: db.prepare("INSERT INTO arp_characters (account_id, slot, name, created_at, updated_at) VALUES (?, ?, ?, ?, ?)"),
    remove: db.prepare("DELETE FROM arp_characters WHERE id = ?"),
    lease: db.prepare("UPDATE arp_characters SET lease_server = ?, lease_until = ?, last_server = ?, lease_rev = rev WHERE id = ?"),
    rename: db.prepare("UPDATE arp_characters SET name = ? WHERE id = ?"),
    edited: db.prepare("UPDATE arp_characters SET lease_rev = rev WHERE id = ?"), // what a server read before this is out of date
    unlease: db.prepare("UPDATE arp_characters SET lease_server = NULL, lease_until = NULL WHERE id = ?"),
    renew: db.prepare(`UPDATE arp_characters SET lease_until = ? WHERE lease_server = ?
      AND account_id IN (SELECT account_id FROM presence_online WHERE server = ? AND plugin_at IS NOT NULL)`),
    put: db.prepare("UPDATE arp_characters SET money = ?, bank = ?, data = ?, rev = rev + 1, updated_at = ? WHERE id = ? AND rev = ?"),
    containerAdd: db.prepare("INSERT INTO arp_containers (kind, character_id, label, created_at) VALUES (?, ?, ?, ?)"),
    containersOf: db.prepare("SELECT * FROM arp_containers WHERE character_id = ? ORDER BY id"),
    container: db.prepare("SELECT * FROM arp_containers WHERE id = ?"),
    containerBump: db.prepare("UPDATE arp_containers SET rev = rev + 1 WHERE id = ? AND rev = ?"),
    cellsPut: db.prepare("UPDATE arp_containers SET cells = ? WHERE id = ?"),
    items: db.prepare("SELECT item, num FROM arp_items WHERE container_id = ? ORDER BY item"),
    itemGet: db.prepare("SELECT num FROM arp_items WHERE container_id = ? AND item = ?"),
    itemPut: db.prepare("INSERT INTO arp_items (container_id, item, num) VALUES (?, ?, ?) ON CONFLICT (container_id, item) DO UPDATE SET num = excluded.num"),
    itemDel: db.prepare("DELETE FROM arp_items WHERE container_id = ? AND item = ?"),
    itemsClear: db.prepare("DELETE FROM arp_items WHERE container_id = ?"),
    kinds: db.prepare("SELECT count(*) AS n FROM arp_items WHERE container_id = ?"),
    admin: db.prepare("SELECT flags FROM arp_admins WHERE account_id = ?"),
    admins: db.prepare(`SELECT a.username, x.flags, x.added_at, b.username AS added_by FROM arp_admins x
      JOIN accounts a ON a.id = x.account_id LEFT JOIN accounts b ON b.id = x.added_by ORDER BY a.username`),
    adminPut: db.prepare(`INSERT INTO arp_admins (account_id, flags, added_by, added_at) VALUES (?, ?, ?, ?)
      ON CONFLICT (account_id) DO UPDATE SET flags = excluded.flags, added_by = excluded.added_by, added_at = excluded.added_at`),
    held: db.prepare("SELECT id, account_id FROM arp_characters WHERE lease_server = ? AND lease_until >= ? ORDER BY id"),
    siteAdmins: db.prepare("SELECT username FROM accounts WHERE role = 'admin' ORDER BY username"),
    adminDel: db.prepare("DELETE FROM arp_admins WHERE account_id = ?"),
    logAdd: db.prepare("INSERT INTO arp_log (account_id, character_id, server, action, detail, at) VALUES (?, ?, ?, ?, ?, ?)"),
    logOf: db.prepare(`SELECT l.id, a.username, l.character_id, l.server, l.action, l.detail, l.at FROM arp_log l
      LEFT JOIN accounts a ON a.id = l.account_id WHERE (? IS NULL OR l.account_id = ?) AND (? IS NULL OR l.action = ?)
      AND (? IS NULL OR l.character_id = ?) AND (? IS NULL OR l.at >= ?) AND (? IS NULL OR l.at <= ?) ORDER BY l.id DESC LIMIT ?`),
    logPrune: db.prepare("DELETE FROM arp_log WHERE at < ?"),
    flowAdd: db.prepare("INSERT INTO arp_flow (server, at, money, items, levels) VALUES (?, ?, ?, ?, ?)"),
    flowOf: db.prepare("SELECT COALESCE(SUM(money), 0) AS money, COALESCE(SUM(items), 0) AS items, COALESCE(SUM(levels), 0) AS levels FROM arp_flow WHERE server = ? AND at >= ?"),
    flowAll: db.prepare("SELECT server, SUM(money) AS money, SUM(items) AS items, SUM(levels) AS levels FROM arp_flow WHERE at >= ? GROUP BY server"),
    dataPut: db.prepare("UPDATE arp_characters SET data = ? WHERE id = ?"),
    flowPrune: db.prepare("DELETE FROM arp_flow WHERE at < ?"),
    serverRow: db.prepare("SELECT * FROM arp_servers WHERE server = ?"),
    serverRows: db.prepare("SELECT s.*, a.username AS by_name FROM arp_servers s LEFT JOIN accounts a ON a.id = s.by_id"),
    serverPut: db.prepare(`INSERT INTO arp_servers (server, blocked, reason, by_id, at) VALUES (?, ?, ?, ?, ?)
      ON CONFLICT (server) DO UPDATE SET blocked = excluded.blocked, reason = excluded.reason, by_id = excluded.by_id, at = excluded.at`),
    find: db.prepare(`SELECT c.*, a.username FROM arp_characters c JOIN accounts a ON a.id = c.account_id
      WHERE a.username LIKE ? ESCAPE '\\' OR c.name LIKE ? ESCAPE '\\' ORDER BY a.username, c.slot LIMIT 200`),
    recent: db.prepare("SELECT c.*, a.username FROM arp_characters c JOIN accounts a ON a.id = c.account_id ORDER BY c.updated_at DESC LIMIT 200"),
    charBump: db.prepare("UPDATE arp_characters SET rev = rev + 1, updated_at = ? WHERE id = ?"),
    exitPut: db.prepare("UPDATE arp_characters SET unsafe_exit = ? WHERE id = ?"),
    heldPut: db.prepare("UPDATE arp_characters SET host_held = ? WHERE id = ?"),
    gone: db.prepare(`SELECT id FROM arp_characters WHERE lease_server = ? AND lease_until >= ? AND unsafe_exit = 0
      AND account_id NOT IN (SELECT account_id FROM presence_online WHERE server = ? AND plugin_at IS NOT NULL)`),
    back: db.prepare(`UPDATE arp_characters SET unsafe_exit = 0 WHERE lease_server = ? AND unsafe_exit = 2
      AND account_id IN (SELECT account_id FROM presence_online WHERE server = ? AND plugin_at IS NOT NULL)`),
  };
  const flagged = new Map(); // server -> when its last over-the-cap flag went to the audit log
  // character id -> its last save: the server, and the revs of the character and its containers before and after. A save
  // marked pending was written before the answer to that one came, as a player left: it names the revs before, and is taken
  // when nothing else has changed since. Kept in memory: after a restart such a save is a conflict, as it was.
  const lastSave = new Map();
  // character id -> "<server> <stay>": the server and the map it was last claimed on. Kept in memory: after a restart no renew
  // notes a character until it is claimed again.
  const claimedOn = new Map();
  // character id -> { at: "<server> <stay>", t, sure }: the game has it in play there. A server saves each character in play every
  // arp_save_interval seconds (300 on H9's servers), and asks for the player's admin letters once, when it has loaded one. Kept in memory:
  // after a restart a save says it again, not in a map's first minutes: that one may be the last of the map before, sent late.
  // who: the slot and the time of joining of the player who has it; once the server's reports name him no more he has left, also
  // when his last save was not taken, and it may be loaded again.
  const playing = new Map();
  const IN_PLAY = 660; // seconds after the last save: two were missed
  const inPlay = (ch, server, stay, t) => {
    const p = playing.get(ch.id);
    if (!p || !p.sure || !stay || p.at !== server + " " + stay || t - p.t > IN_PLAY || ch.lease_server !== server) return false;
    return !p.who || deps.stays.here(server, ch.account_id, p.who);
  };
  function played(ch, server, stay, t, loaded = false) {
    if (!stay) return;
    const at = server + " " + stay;
    const was = playing.get(ch.id);
    const who = !loaded && was && was.at === at && was.who ? was.who : deps.stays.of(server, ch.account_id);
    playing.set(ch.id, { at, t, who, sure: claimedOn.get(ch.id) === at || (!claimedOn.has(ch.id) && t - Number(stay.split(" ").pop()) > 180) });
  }

  // A call for a player who has a character in play on that very map: nobody there may load it, or another of theirs, a second time, or
  // delete one, before it is let go. The game server lets go of a character before it takes another, so its own players are not refused.
  // Staff see it in the central log (once in ten minutes for an account, a server and a call).
  // slot: the character a delete is about. The very player who has one in play may delete another of theirs meanwhile; somebody else who
  // says that account may not, and the one in play is never deleted.
  const refusals = new Map();
  function notTwice(account, server, on, call, slot = 0) {
    const t = now();
    const ch = q.list.all(account.id).find((c) => inPlay(c, server, on.stay, t));
    if (!ch) return;
    const who = playing.get(ch.id).who;
    if (slot && ch.slot !== slot && who && who === deps.stays.of(server, account.id)) return;
    const k = account.id + " " + server + " " + call;
    if (t - (refusals.get(k) ?? -Infinity) >= 600) {
      if (refusals.size > 2000) refusals.clear();
      refusals.set(k, t);
      record(account, ch, server, "refused", { call, why: "in play here already" });
      log.warn("arp.in_play_twice", { server, account: account.username, character: ch.name, call });
    }
    throw new HttpError(409, "in_play_here", ch.name + " is in play on this server already.");
  }

  // A release: how the player left (body clean true, false, or not said) sets or takes off the mark (unsafe_exit, the lease above)
  function exited(ch, clean) {
    claimedOn.delete(ch.id);
    playing.delete(ch.id);
    const v = clean === true ? 0 : clean === false ? 1 : ch.unsafe_exit === 2 ? 0 : ch.unsafe_exit;
    if (v !== ch.unsafe_exit) q.exitPut.run(v, ch.id);
    // a local host's hold: a release that says how he left settles it (false is the mark above); one that says nothing (a map's end) keeps it
    if (ch.host_held && typeof clean === "boolean") q.heldPut.run(0, ch.id);
  }
  function follows(ch, server, body, plan) {
    const l = body.pending === true ? lastSave.get(ch.id) : null;
    return !!l && l.server === server && l.was === body.rev && l.now === ch.rev &&
      plan.every((p) => l.containers.has(p.cur.id) && l.containers.get(p.cur.id)[0] === p.rev && l.containers.get(p.cur.id)[1] === p.cur.rev);
  }

  // ---- shared checks ------------------------------------------------------------------------------------------------

  // Whether havoc9.org authenticates the server now (preset.js): the store is for those alone. The browser's chain is green
  // on a roleplay map whatever the server runs; here what it runs is asked on every map.
  function authentic(server) {
    const v = preset.verdict(server);
    // a developer's server (preset.js official) is in on any central map: "mod" there is only what its build lists
    const developer = v.code === "mod" && preset.developer && preset.developer(server);
    if (!AUTHENTIC.includes(v.code) && !developer) return { ok: false, why: v.why };
    return preset.official(server);
  }

  // What a call answers that wants something new on a map that is not listed. With characters in play the server goes on until
  // they are let go, and only this call is refused.
  function offList(on, server, t) {
    if (server && q.held.all(server, t).length) return new HttpError(403, "map_closed", on.why + ": whoever is in play here is still saved, and nobody else can be loaded.");
    return new HttpError(403, "not_authenticated", on.why + ": this server keeps its own ARP database here.", { body: { reason: "map" } });
  }

  // The server, the map it calls from (on, arpmaps.js), and the player's account: what every call starts with.
  async function serverCall(req, rc, { write, player = true, maxBytes = 65536 } = {}) {
    live.refresh();
    limit("serverCallsPerIp", ipKey(rc.ip));
    const { server, body } = await serverAuth.verify(req, (srv) => enrollment.candidates(srv), { maxBytes });
    limit(write ? "dataWritePerServer" : "dataReadPerServer", server);
    const on = maps.from(server, body);
    if (!on.open) throw offList(on);
    const a = authentic(server);
    if (!a.ok) throw new HttpError(403, "not_authenticated", "havoc9.org does not authenticate this server now (" + a.why + "): it keeps its own ARP database.");
    const b = q.serverRow.get(server);
    if (b && b.blocked === 1) throw new HttpError(403, "blocked", "H9's admins have cut this server off from the central ARP database" + (b.reason ? ": " + b.reason : "") + ".");
    return player ? { server, body, on, account: playerAccount(server, body.id, body.at ?? null) } : { server, body, on };
  }

  // The account of a player the server has in game now, proven and not banned. at: the player's slot, which the plugin of 1.75 names in
  // every call. An id is anyone's to announce; the account speaks only from the slot that gave the proof. A plugin that names none (1.74)
  // is held to notTwice alone.
  function playerAccount(server, id, at = null) {
    const who = community.presentAccount(server, id);
    if (at !== null) {
      if (!Number.isSafeInteger(at) || at < 1 || at > 255) throw new HttpError(400, "bad_request", "at is the player's slot, 1 to 255.");
      if (who.slot !== at) {
        log.warn("arp.other_slot", { server, account: who.account.username, at, proven: who.slot });
        throw new HttpError(403, "not_here", "No proof from that player slot that the account is in it.");
      }
    }
    if (!who.verified) throw new HttpError(403, "unverified", "The central ARP database needs a game that proves the player id.");
    if (community.sanctioned(who.account.id, null, "ban")) throw new HttpError(403, "banned", "Banned.");
    return who.account;
  }

  // A new character goes in slots 1 to s.slots. A character already in a higher slot (the limit lowered since) is
  // still listed, claimed, saved and deleted as any other: lowering slots never takes a character away.
  function slotOf(body, { create = false } = {}) {
    const top = create ? s.slots : SLOT_LIMIT;
    if (!Number.isSafeInteger(body.slot) || body.slot < 1 || body.slot > top) throw new HttpError(400, "bad_request", "slot: 1 to " + top + ".");
    return body.slot;
  }

  function characterOrThrow(account, slot) {
    const ch = q.bySlot.get(account.id, slot);
    if (!ch) throw new HttpError(404, "not_found", "No character in that slot.");
    return ch;
  }

  const leasedBy = (ch, t) => (ch.lease_server && ch.lease_until >= t ? ch.lease_server : null);

  // Whether this server may write it. A lease that ran out is still this server's until another claims the character or an
  // admin ends it: nobody has written since, and an hour without havoc9.org costs no player what he did in it.
  function mustHold(ch, server) {
    if (ch.lease_server !== server) throw new HttpError(409, "not_leased", "This server does not hold that character: claim it first.");
  }

  function itemsOf(id) {
    const out = {};
    for (const r of q.items.all(id)) out[r.item] = r.num;
    return out;
  }

  function cellsOf(k) {
    if (!k.cells) return null;
    try {
      const v = JSON.parse(k.cells);
      return Array.isArray(v) ? v : null;
    } catch (e) {
      return null;
    }
  }

  const containerView = (k) => {
    const cells = cellsOf(k);
    return { id: k.id, kind: k.kind, label: k.label, rev: k.rev, items: itemsOf(k.id), ...(cells ? { cells } : {}) };
  };

  function dataOf(ch) {
    try {
      const d = JSON.parse(ch.data);
      return d && typeof d === "object" && !Array.isArray(d) ? d : {};
    } catch (e) {
      return {};
    }
  }

  // The adventure part as the list of characters shows it: all but the character file. null: never on an adventure.
  function adventureView(ch) {
    const a = dataOf(ch).adventure;
    if (!a || typeof a !== "object") return null;
    const { save: file, ...rest } = a;
    return rest;
  }

  function characterView(ch, t, full) {
    const where = leasedBy(ch, t);
    const v = {
      slot: ch.slot, name: ch.name, money: ch.money, bank: ch.bank, rev: ch.rev,
      where: where ? { server: where, name: serverName(where), seconds: ch.lease_until - t } : null,
      last: ch.last_server ? { server: ch.last_server, name: serverName(ch.last_server) } : null,
      updated: iso(ch.updated_at),
      gender: dataOf(ch).gender === "female" ? "female" : "male",
      adventure: adventureView(ch),
    };
    if (full) {
      v.id = ch.id;
      v.data = JSON.parse(ch.data);
      v.containers = q.containersOf.all(ch.id).map(containerView);
    }
    return v;
  }

  // What a deletion keeps in the log beside name, slot and money, for the way back (arpcheck.js)
  const kept = (ch) => ({ data: ch.data, created: ch.created_at, containers: q.containersOf.all(ch.id).map((k) => ({ id: k.id, kind: k.kind, label: k.label, items: itemsOf(k.id) })) });

  function record(account, ch, server, action, detail) {
    q.logAdd.run(account ? account.id : null, ch ? ch.id : null, server, action, detail ? JSON.stringify(detail) : null, now());
  }

  // A save's adventure part, checked. Its file is msscript's own: here it is only base64 of a limited length, and the
  // server that loads it checks it as it reads it.
  function cleanAdventure(a) {
    if (!a || typeof a !== "object" || Array.isArray(a)) throw new HttpError(400, "bad_adventure", "adventure: a JSON object.");
    if (typeof a.save !== "string" || !BASE64.test(a.save) || a.save.length % 4 !== 0) throw new HttpError(400, "bad_adventure", "adventure.save: base64.");
    if (a.save.length > s.adventureMax) throw new HttpError(413, "too_large", "adventure.save: at most " + s.adventureMax + " characters.");
    if (!whole(a.level, 1000) || !whole(a.gold, s.moneyMax)) throw new HttpError(400, "bad_adventure", "adventure: level 0 to 1000, gold 0 to " + s.moneyMax + ".");
    const v = { save: a.save, level: a.level, gold: a.gold };
    for (const [k, max] of Object.entries(ADV_TEXT)) {
      const text = a[k] === undefined || a[k] === null ? "" : String(a[k]);
      if (text.length > max || !/^[\x20-\x7e]*$/.test(text)) throw new HttpError(400, "bad_adventure", "adventure." + k + ": at most " + max + " printable ASCII characters.");
      v[k] = text;
    }
    if (!LOOK.test(v.look)) v.look = ""; // what is no model's name is not kept, and the save goes on
    return v;
  }

  function cleanGender(v) {
    if (v === undefined || v === null || v === "") return "male";
    if (v !== "male" && v !== "female") throw new HttpError(400, "bad_gender", "gender: male or female.");
    return v;
  }

  function cleanItems(items) {
    if (!items || typeof items !== "object" || Array.isArray(items)) throw new HttpError(400, "bad_request", "items: { name: count }.");
    const entries = Object.entries(items);
    if (entries.length > s.itemKinds) throw new HttpError(413, "too_many_kinds", "At most " + s.itemKinds + " kinds of item in a container.");
    for (const [name, num] of entries) {
      if (!ITEM.test(name)) throw new HttpError(400, "bad_item", "An item name is 1 to 48 printable ASCII characters.");
      if (!whole(num, s.itemMax) || num === 0) throw new HttpError(400, "bad_count", "A count is 1 to " + s.itemMax + ".");
    }
    return entries;
  }

  // A container's cells, checked: undefined when the save names none, null to take them out, else [[cell, item, count], ...] by cell.
  function cleanCells(cells) {
    if (cells === undefined || cells === null) return cells;
    if (!Array.isArray(cells)) throw new HttpError(400, "bad_cells", "cells: [[cell, item, count], ...].");
    if (cells.length > 256) throw new HttpError(413, "too_many_cells", "At most 256 cells in a container.");
    const seen = new Set();
    for (const c of cells) {
      if (!Array.isArray(c) || c.length !== 3) throw new HttpError(400, "bad_cells", "cells: [[cell, item, count], ...].");
      const [at, item, num] = c;
      if (!whole(at, 255)) throw new HttpError(400, "bad_cells", "A cell is 0 to 255.");
      if (seen.has(at)) throw new HttpError(400, "bad_cells", "One stack to a cell.");
      seen.add(at);
      if (typeof item !== "string" || !ITEM.test(item)) throw new HttpError(400, "bad_item", "An item name is 1 to 48 printable ASCII characters.");
      if (!whole(num, s.itemMax) || num === 0) throw new HttpError(400, "bad_count", "A count is 1 to " + s.itemMax + ".");
    }
    return cells.map(([at, item, num]) => [at, item, num]).sort((a, b) => a[0] - b[0]);
  }

  // A time in a query: unix seconds or an ISO date; null when not given.
  function timeParam(v, what) {
    if (v === null || v === "") return null;
    const n = /^\d{1,12}$/.test(v) ? Number(v) : Math.floor(Date.parse(v) / 1000);
    if (!Number.isSafeInteger(n)) throw new HttpError(400, "bad_request", what + ": unix seconds or an ISO date.");
    return n;
  }

  function logView(r) {
    let detail = null;
    if (r.detail) {
      try {
        detail = JSON.parse(r.detail);
      } catch (e) {
        detail = r.detail;
      }
    }
    return { ...r, at: iso(r.at), detail };
  }

  // ---- characters ---------------------------------------------------------------------------------------------------

  router.post("/api/presence/arp/characters", async (req, res, rc) => {
    const { server, account, on } = await serverCall(req, rc, { write: false });
    const t = now();
    const list = q.list.all(account.id);
    if (on.why && !list.some((ch) => ch.lease_server === server)) throw offList(on, server, t);
    const picked = space.coming(account, server, t) || follow.coming(account, server, t);
    const aboard = list.find((ch) => travel.coming(ch, server, t)) || list.find((ch) => ch.id === picked); // it comes by ship: it is the one that plays here
    rc.json(200, { ok: true, account: account.username, slots: s.slots, renewSeconds: s.renewSeconds, ...(aboard ? { aboard: aboard.slot } : {}),
      characters: list.map((ch) => characterView(ch, t, false)) });
  }, { csrf: false });

  router.post("/api/presence/arp/create", async (req, res, rc) => {
    const { server, body, account, on } = await serverCall(req, rc, { write: true });
    if (on.why) throw offList(on, server, now());
    const slot = slotOf(body, { create: true });
    const name = cleanText(String(body.name || "")).trim();
    if (!NAME.test(name)) throw new HttpError(400, "bad_name", "A name is 1 to 32 printable ASCII characters.");
    const gender = cleanGender(body.gender);
    const t = now();
    let ch;
    tx(() => {
      if (q.bySlot.get(account.id, slot)) throw new HttpError(409, "taken", "That slot already has a character.");
      deaths.named(name, server, body.reuse);
      q.add.run(account.id, slot, name, t, t);
      // starter: its first items are still due (arp_h9_starter_items); the server that gives them takes the mark out with the same save
      q.dataPut.run(JSON.stringify({ gender, starter: 1 }), q.bySlot.get(account.id, slot).id);
      ch = q.bySlot.get(account.id, slot);
      q.containerAdd.run("inventory", ch.id, "", t);
      q.containerAdd.run("bank", ch.id, "", t);
      record(account, ch, server, "create", { slot, name });
    });
    rc.json(200, { ok: true, character: characterView(ch, t, false) });
  }, { csrf: false });

  router.post("/api/presence/arp/delete", async (req, res, rc) => {
    const { server, body, account, on } = await serverCall(req, rc, { write: true });
    const slot = slotOf(body);
    notTwice(account, server, on, "delete", slot);
    const t = now();
    tx(() => {
      const ch = characterOrThrow(account, slot);
      if (String(body.name || "") !== ch.name) throw new HttpError(400, "confirm", "Type the character's name to delete it.");
      const holder = leasedBy(ch, t);
      if (holder && holder !== server) throw new HttpError(409, "elsewhere", "That character is in play on another server.");
      if (ships.owns(ch)) throw new HttpError(409, "has_ships", "That character owns a ship: transfer or scuttle it first.");
      if (factions.leadsOne(ch)) throw new HttpError(409, "leads_faction", "That character leads a faction: make somebody else leader first, or end it.");
      record(account, ch, server, "delete", { slot, name: ch.name, money: ch.money, bank: ch.bank, ...kept(ch) });
      q.remove.run(ch.id);
    });
    rc.json(200, { ok: true });
  }, { csrf: false });

  // ---- the lease ----------------------------------------------------------------------------------------------------

  router.post("/api/presence/arp/claim", async (req, res, rc) => {
    const { server, body, account, on } = await serverCall(req, rc, { write: true });
    const slot = slotOf(body);
    notTwice(account, server, on, "claim");
    const t = now();
    let out;
    tx(() => {
      const ch = characterOrThrow(account, slot);
      if (on.why && ch.lease_server !== server) throw offList(on, server, t); // the one it holds already is loaded again, as after an admin's edit
      const holder = leasedBy(ch, t);
      if (holder && holder !== server) {
        out = { status: 409, body: { error: "elsewhere", message: "That character is in play on " + serverName(holder) + ".",
          server: holder, name: serverName(holder), seconds: ch.lease_until - t } };
        return;
      }
      // one character of an account in play at a time: another this server holds is let go
      for (const other of q.list.all(account.id)) {
        if (other.id === ch.id) continue;
        const h = leasedBy(other, t);
        if (h && h !== server) {
          out = { status: 409, body: { error: "other_in_play", message: other.name + " is in play on " + serverName(h) + ".", server: h, name: serverName(h), seconds: other.lease_until - t } };
          return;
        }
        if (other.lease_server) q.unlease.run(other.id);
      }
      // a character that this server already holds was let aboard by the claim before (ARP_H9Central claims it twice: char_central)
      if (body.space === true && holder !== server) space.gate(account, ch, server, t);
      ships.arrive(account, ch, server, t);
      const menu = space.arrive(account, server, t);
      const aboard = travel.arrive(ch, server, t) || menu;
      factions.arrive(ch);
      const followed = follow.coming(account, server, t) !== null;
      follow.arrive(account, server, t);
      const followers = listenOwner(server) === account.id ? follow.expected(server, t) : 0;
      // its last session ended unsafely (the lease above); a ship or a leader that brought it here moved it, not its player
      // host_held: the host of a local game still held it when this claim came; only a map change's reload (body.reload) is no exit
      const unsafeExit = !aboard && !followed && (ch.unsafe_exit === 1 || (ch.unsafe_exit === 2 && holder !== server) || (ch.host_held === 1 && body.reload !== true));
      if (ch.unsafe_exit) q.exitPut.run(0, ch.id);
      // the host of a local game (ARP_H9Central says host) holds it until he leaves the clean way, so that closing the game counts as
      // an unsafe exit even when its release never comes out of the closing game
      const held = body.host === true ? 1 : 0;
      if (held !== (ch.host_held || 0)) q.heldPut.run(held, ch.id);
      if (on.stay) claimedOn.set(ch.id, server + " " + on.stay);
      else claimedOn.delete(ch.id);
      q.lease.run(server, t + s.leaseSeconds, server, ch.id);
      if (!holder) record(account, ch, server, "claim", { slot, money: ch.money, bank: ch.bank, rev: ch.rev, ...(unsafeExit ? { unsafeExit } : {}) });
      out = { status: 200, body: { ok: true, leaseSeconds: s.leaseSeconds, renewSeconds: s.renewSeconds, ck: s.ck, piecepayCap: s.piecepayCap, character: characterView(q.byId.get(ch.id), t, true),
        member: "c" + ch.id, account: "a" + account.id, bars: bars.of([ch], t), ships: ships.of(ch, t), ...(aboard ? { aboard } : {}), ...(followers ? { follow: followers } : {}), ...(follow.web(account, server) ? { web: 1 } : {}), ...(unsafeExit ? { unsafeExit } : {}), ...factions.of(ch) } };
    });
    rc.json(out.status, out.body);
  }, { csrf: false });

  router.post("/api/presence/arp/renew", async (req, res, rc) => {
    const { server, body, on } = await serverCall(req, rc, { write: true, player: false, maxBytes: 8192 });
    const t = now();
    const r = q.renew.run(t + s.leaseSeconds, server, server);
    q.back.run(server, server);
    if (on.stay) for (const g of q.gone.all(server, t, server)) if (claimedOn.get(g.id) === server + " " + on.stay) q.exitPut.run(2, g.id);
    const held = q.held.all(server, t);
    rc.json(200, { ok: true, renewed: Number(r.changes), leaseSeconds: s.leaseSeconds, renewSeconds: s.renewSeconds, piecepayCap: s.piecepayCap, ...ships.renew(server, t), ...deaths.renew(server, t), admins: held.map((h) => ["c" + h.id, flagsOf(accounts.getById(h.account_id))]), bars: bars.of(held, t), arrivals: on.why ? [] : travel.arrivals(server, t), ...(on.why ? { closing: true } : {}), invites: space.invites(server, t), passes: space.passes(server, t), ...(follow.expected(server, t) ? { follows: follow.expected(server, t) } : {}), ...factions.news(body.factions) });
  }, { csrf: false });

  // A save: the character's money, bank, data and adventure, and its containers' items, each named with the rev it read.
  // All of it or none. Answers the new revs.
  function save(account, ch, server, body, t) {
    const p = prepare(account, ch, server, body, t);
    return p.out || overCap(server, t, p.made) || { status: 200, body: { ok: true, ...p.write() } };
  }

  // A save checked and not yet written: { out } when it is refused, else what it creates (made) and the function that
  // writes it. A commit (arpships.js) checks all its parts, counts them together, and then writes them.
  function prepare(account, ch, server, body, t, ordered = null) {
    if (!Number.isSafeInteger(body.rev)) throw new HttpError(400, "bad_request", "rev: the character's rev you read.");
    if (!whole(body.money, s.moneyMax) || !owing(body.bank, s.moneyMax)) throw new HttpError(400, "bad_money", "money: a whole number from 0 to " + s.moneyMax + "; bank: the same, or a debt as large.");
    let data = ch.data;
    if (body.data !== undefined) {
      if (!body.data || typeof body.data !== "object" || Array.isArray(body.data)) throw new HttpError(400, "bad_data", "data: a JSON object.");
    }
    const was = dataOf(ch);
    const adventure = body.adventure === undefined || body.adventure === null ? null : cleanAdventure(body.adventure);
    if (body.data !== undefined || adventure) {
      const next = { ...was };
      for (const [k, v] of Object.entries(body.data || {})) {
        if (k === "adventure" || k === "gender" || k === "__proto__") continue; // the first is the save's own field, the second the character's for good
        if (v === null) delete next[k];
        else next[k] = v;
      }
      if (adventure) next.adventure = adventure;
      data = JSON.stringify(next);
      if (Buffer.byteLength(data) > s.dataMax) throw new HttpError(413, "too_large", "data: at most " + s.dataMax + " bytes.");
    }
    const containers = Array.isArray(body.containers) ? body.containers : [];
    const own = new Map(q.containersOf.all(ch.id).map((k) => [k.id, k]));
    const plan = [];
    for (const k of containers) {
      const cur = own.get(k && k.id);
      if (!cur) throw new HttpError(403, "not_yours", "A save names only the character's own containers.");
      if (!Number.isSafeInteger(k.rev)) throw new HttpError(400, "bad_request", "Each container needs the rev you read.");
      const items = ships.deeds(server, Object.keys(itemsOf(cur.id)), new Map(cleanItems(k.items)), account, ch);
      if (k.keep !== undefined) {
        if (!Array.isArray(k.keep) || k.keep.length > s.itemKinds) throw new HttpError(400, "bad_request", "keep: the names of the items to leave as they are.");
        const there = itemsOf(cur.id);
        for (const name of k.keep) {
          items.delete(name);
          if (typeof name === "string" && Object.hasOwn(there, name)) items.set(name, there[name]);
        }
        if (items.size > s.itemKinds) throw new HttpError(413, "too_many_kinds", "At most " + s.itemKinds + " kinds of item in a container.");
      }
      plan.push({ cur, rev: k.rev, items: [...items], cells: cleanCells(k.cells) });
    }
    if (ordered ? !ordered(body.rev, plan) : (body.rev !== ch.rev || plan.some((p) => p.rev !== p.cur.rev)) && !follows(ch, server, body, plan)) {
      playing.delete(ch.id); // the server loads it again
      return { out: { status: 409, body: { error: "conflict", message: "Changed since you read it.", character: characterView(ch, t, true) } } };
    }
    let itemsMade = 0;
    for (const p of plan) {
      const before = itemsOf(p.cur.id);
      const after = Object.fromEntries(p.items);
      for (const k of new Set([...Object.keys(before), ...Object.keys(after)])) itemsMade += (after[k] || 0) - (before[k] || 0);
    }
    const advWas = (was.adventure && typeof was.adventure === "object" && was.adventure) || {};
    const goldMade = adventure ? adventure.gold - (Number(advWas.gold) || 0) : 0;
    const levelsMade = adventure ? Math.max(0, adventure.level - (Number(advWas.level) || 0)) : 0;
    // a debt hides no money that was made: 1000 in the wallet and -1000 in the bank are 1000
    const moneyMade = body.money + Math.max(0, body.bank) - (ch.money + Math.max(0, ch.bank)) + goldMade;
    return { made: { money: moneyMade, items: itemsMade, levels: levelsMade }, write };

    function write() {
      const changed = {};
      for (const p of plan) {
        const before = itemsOf(p.cur.id);
        const after = Object.fromEntries(p.items);
        const diff = {};
        for (const k of new Set([...Object.keys(before), ...Object.keys(after)])) if ((before[k] || 0) !== (after[k] || 0)) diff[k] = (after[k] || 0) - (before[k] || 0);
        if (p.cells !== undefined) {
          const cells = p.cells ? p.cells.filter(([, item]) => Object.hasOwn(after, item)) : null;
          q.cellsPut.run(cells && cells.length ? JSON.stringify(cells) : null, p.cur.id);
        }
        if (!Object.keys(diff).length) continue;
        q.itemsClear.run(p.cur.id);
        for (const [item, num] of p.items) q.itemPut.run(p.cur.id, item, num);
        q.containerBump.run(p.cur.id, p.cur.rev);
        changed[p.cur.id] = diff;
      }
      q.put.run(body.money, body.bank, data, t, ch.id, ch.rev);
      record(account, ch, server, "save", { money: [ch.money, body.money], bank: [ch.bank, body.bank], items: changed,
        ...(adventure ? { level: [Number(advWas.level) || 0, adventure.level], gold: [Number(advWas.gold) || 0, adventure.gold] } : {}) });
      const after = { rev: q.byId.get(ch.id).rev, containers: q.containersOf.all(ch.id).map((k) => ({ id: k.id, rev: k.rev })) };
      lastSave.set(ch.id, { server, was: ch.rev, now: after.rev, containers: new Map(after.containers.map((k) => [k.id, [own.get(k.id) ? own.get(k.id).rev : k.rev, k.rev]])) });
      return after;
    }
  }

  // The cap: what a save or a commit creates, added to what the server's saves created in the last hour. null: it fits, and is counted.
  function overCap(server, t, { money: moneyMade, items: itemsMade, levels: levelsMade }) {
    const hour = q.flowOf.get(server, t - 3600);
    const cap = listenOwner(server) ? { money: s.ownMoneyPerHour, items: s.ownItemsPerHour, levels: s.ownLevelsPerHour } : { money: s.serverMoneyPerHour, items: s.serverItemsPerHour, levels: s.serverLevelsPerHour };
    const overMoney = cap.money > 0 && moneyMade > 0 && hour.money + moneyMade > cap.money;
    const overItems = cap.items > 0 && itemsMade > 0 && hour.items + itemsMade > cap.items;
    const overLevels = cap.levels > 0 && levelsMade > 0 && hour.levels + levelsMade > cap.levels;
    if (overMoney || overItems || overLevels) {
      const last = flagged.get(server) || 0;
      if (t - last >= 3600) {
        flagged.set(server, t);
        log.warn("arp.over_cap", { server, money: hour.money + moneyMade, items: hour.items + itemsMade, levels: hour.levels + levelsMade });
        if (audit) audit.record({ actor: null, action: "arp.server.over_cap", target: null, targetName: server, subject: "central ARP",
          detail: "created in an hour: money " + (hour.money + moneyMade) + " (cap " + cap.money + "), items " + (hour.items + itemsMade) + " (cap " + cap.items + "), levels " + (hour.levels + levelsMade) + " (cap " + cap.levels + ")" });
      }
      return { status: 409, body: { error: "limit", message: "This server's saves create more " + (overMoney ? "money" : overItems ? "items" : "levels") + " in an hour than the central database allows: H9's admins have been told." } };
    }
    q.flowAdd.run(server, t, moneyMade, itemsMade, levelsMade);
    return null;
  }

  router.post("/api/presence/arp/save", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const slot = slotOf(body);
    const t = now();
    let out;
    tx(() => {
      const ch = characterOrThrow(account, slot);
      mustHold(ch, server);
      out = save(account, ch, server, body, t);
    });
    rc.json(out.status, out.body);
  }, { csrf: false });

  router.post("/api/presence/arp/release", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const slot = slotOf(body);
    const t = now();
    let out = { status: 200, body: { ok: true } };
    tx(() => {
      const ch = characterOrThrow(account, slot);
      if (leasedBy(ch, t) && ch.lease_server !== server) throw new HttpError(409, "not_leased", "Another server holds that character.");
      if (body.save) mustHold(ch, server);
      if (body.save) {
        out = save(account, ch, server, { ...body.save }, t);
        if (out.status !== 200) return;
      }
      q.unlease.run(ch.id);
      lastSave.delete(ch.id);
      exited(ch, body.clean);
      record(account, ch, server, "release", { slot, ...(typeof body.clean === "boolean" ? { clean: body.clean } : {}) });
    });
    rc.json(out.status, out.body);
  }, { csrf: false });

  // ---- containers ---------------------------------------------------------------------------------------------------

  // A container this server may change: one of a character it holds now, or a shared one (no character).
  function containerHere(id, server, t) {
    const k = Number.isSafeInteger(id) ? q.container.get(id) : null;
    if (!k) throw new HttpError(404, "no_container", "No such container.");
    if (k.character_id !== null) {
      const ch = q.byId.get(k.character_id);
      if (!ch || ch.lease_server !== server) throw new HttpError(409, "not_leased", "That container's character is not held by this server.");
    }
    return k;
  }

  router.post("/api/presence/arp/move", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    if (!ITEM.test(String(body.item || ""))) throw new HttpError(400, "bad_item", "An item name is 1 to 48 printable ASCII characters.");
    if (!whole(body.num, s.itemMax) || body.num === 0) throw new HttpError(400, "bad_count", "num: 1 to " + s.itemMax + ".");
    if (body.from === body.to) throw new HttpError(400, "bad_request", "from and to are two different containers.");
    const t = now();
    let out;
    tx(() => {
      const from = containerHere(body.from, server, t);
      const to = containerHere(body.to, server, t);
      if ((body.fromRev !== undefined && body.fromRev !== from.rev) || (body.toRev !== undefined && body.toRev !== to.rev)) {
        out = { status: 409, body: { error: "conflict", message: "Changed since you read it.", from: containerView(from), to: containerView(to) } };
        return;
      }
      const have = (q.itemGet.get(from.id, body.item) || { num: 0 }).num;
      if (have < body.num) {
        out = { status: 409, body: { error: "not_enough", message: "Only " + have + " there.", have } };
        return;
      }
      const there = (q.itemGet.get(to.id, body.item) || { num: 0 }).num;
      if (!there && q.kinds.get(to.id).n >= s.itemKinds) throw new HttpError(413, "too_many_kinds", "That container holds " + s.itemKinds + " kinds already.");
      if (there + body.num > s.itemMax) throw new HttpError(413, "too_many", "A container holds at most " + s.itemMax + " of one item.");
      if (have === body.num) q.itemDel.run(from.id, body.item);
      else q.itemPut.run(from.id, body.item, have - body.num);
      q.itemPut.run(to.id, body.item, there + body.num);
      q.containerBump.run(from.id, from.rev);
      q.containerBump.run(to.id, to.rev);
      record(account, null, server, "move", { from: from.id, to: to.id, item: body.item, num: body.num });
      out = { status: 200, body: { ok: true, from: { id: from.id, rev: from.rev + 1 }, to: { id: to.id, rev: to.rev + 1 } } };
    });
    rc.json(out.status, out.body);
  }, { csrf: false });

  // ---- ships, and several things in one step ------------------------------------------------------------------------

  const siteAdmin = (handler) => auth.requireRole("admin", async (req, res, rc) => {
    live.refresh();
    return handler(req, res, rc);
  });

  const maps = createArpMaps({ db, router, tx, HttpError, s, now, iso, record, siteAdmin, audit, serverName });

  const bars = createArpBars({ db, router, tx, HttpError, accounts, now, iso, record, siteAdmin, audit });

  const benches = createArpBenches({ db, router, tx, HttpError, s, now, record, serverCall, listed: maps.listed });

  const owed = db.prepare("INSERT INTO arp_owed (member, amount, why, at) VALUES (?, ?, ?, ?)");
  const stalls = createArpStalls({ db, router, tx, HttpError, s, now, record, serverCall, listed: maps.listed, owe: (member, amount, why, t) => owed.run(member, amount, why, t) });

  const factions = createArpFactions({ db, router, tx, HttpError, now, whole, iso, record, siteAdmin, audit, serverCall, benches, stalls });

  const ships = createArpShips({ listenOwner, factions, offList, db, router, tx, HttpError, s, q, accounts, now, whole, iso, serverName, serverCall, playerAccount, slotOf, characterOrThrow,
    leasedBy, mustHold, prepare, overCap, record, siteAdmin, forget: (ch) => lastSave.delete(ch.id), exited, played, loadedAgain: (id) => playing.delete(id), ITEM, audit, trips: (server, t) => travel.trips(server, t), landed: (ship, server) => travel.landed(ship, server), flying: (sh, t) => travel.flying(sh, t), guests: (sh, t) => space.guests(sh, t),
    deaths: { died: (ch, b) => deaths.died(ch, b), bury: (...a) => deaths.bury(...a), heirs: () => deaths.heirs() } });
  const deaths = createArpDeaths({ db, router, tx, HttpError, s, q, now, iso, record, siteAdmin, audit, serverCall, serverName, factions, ships,
    spared: (ch) => flagsOf(accounts.getById(ch.account_id)) !== "",
    // h9_ck_reusename 1 counts on a dedicated server (serverCall lets only authenticated ones this far), and in a player's own game only when he is a site admin
    mayReuse: (server) => !enrollment.isListen(server) || (accounts.getById(listenOwner(server)) || {}).role === "admin" });

  // the servers a ship can fly to: havoc9.org authenticates and lists them, their map is a central one, and they are nobody's own game
  // a server anybody may be sent to: havoc9.org authenticates and lists it, it is not cut off and is nobody's private game
  const reachable = (server) => {
    const b = q.serverRow.get(server);
    return (b && b.blocked === 1) || !authentic(server).ok || !deps.portInfo ? null : deps.portInfo(server);
  };
  const port = (server) => {
    const v = reachable(server);
    return v && maps.listed(v.map) ? v : null;
  };
  const travel = createArpTravel({ beam: (...a) => space.beam(...a), db, router, tx, HttpError, now, whole, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, ships, port, reachable, listenOwner, s });
  const squads = createArpSquads({ db, router, tx, HttpError, now, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, serverName });
  const space = createArpSpace({ squads, offList, openPort: travel.openPort, lost: travel.lost, db, router, tx, HttpError, s, now, record, serverCall, playerAccount, slotOf, characterOrThrow, mustHold, leasedBy, ships, port, serverName, accounts, limit, ipKey,
    peers: deps.peers || null, listenOwner, banned: (id) => community.sanctioned(id, null, "ban") });
  const follow = createArpFollow({ friends: deps.friends || null, requireSession: deps.auth ? deps.auth.requireSession : null, relayPassword: (server) => space.relayPassword(server), db, router, tx, HttpError, now, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, accounts, limit, ipKey,
    peers: deps.peers || null, listenOwner, banned: (id) => community.sanctioned(id, null, "ban") });

  const desk = createArpAdmin({ db, router, tx, HttpError, s, q, accounts, now, whole, record, siteAdmin, audit, leasedBy, serverName, factions, ships, ITEM });
  createArpCheck({ db, router, tx, HttpError, s, q, accounts, now, iso, whole, record, siteAdmin, audit, leasedBy, serverName, listenOwner, factions, ships, desk, rise: deaths.rise, ITEM });

  // ---- central admins -----------------------------------------------------------------------------------------------

  function flagsOf(account) {
    if (account.role === "admin") return "*";
    const r = q.admin.get(account.id);
    return r ? r.flags : "";
  }

  router.post("/api/presence/arp/admin", async (req, res, rc) => {
    const { server, account, on } = await serverCall(req, rc, { write: false });
    // asked when a character has been loaded: it is in play from now on
    const t = now();
    if (on.stay) for (const ch of q.list.all(account.id)) if (leasedBy(ch, t) === server && claimedOn.get(ch.id) === server + " " + on.stay) played(ch, server, on.stay, t, true);
    rc.json(200, { ok: true, account: account.username, flags: flagsOf(account) });
  }, { csrf: false });

  router.get("/api/presence/arp/admins", siteAdmin(async (req, res, rc) => {
    rc.json(200, { ok: true, admins: q.admins.all().map((r) => ({ username: r.username, flags: r.flags, addedBy: r.added_by, added: iso(r.added_at) })), site: q.siteAdmins.all().map((r) => r.username) });
  }));

  router.put("/api/presence/arp/admins/:username", siteAdmin(async (req, res, rc) => {
    const a = accounts.getByUsername(rc.params.username);
    if (!a) throw new HttpError(404, "not_found", "No such account.");
    const body = await rc.body();
    const flags = String(body.flags || "").toLowerCase();
    if (!FLAGS.test(flags)) throw new HttpError(400, "bad_flags", "flags: ARP's access letters (a to z), or * for all.");
    q.adminPut.run(a.id, flags, rc.account.id, now());
    if (audit) audit.record({ actor: rc.account, action: "arp.admin.set", target: a, subject: "central ARP", detail: flags });
    rc.json(200, { ok: true });
  }));

  router.delete("/api/presence/arp/admins/:username", siteAdmin(async (req, res, rc) => {
    const a = accounts.getByUsername(rc.params.username);
    if (!a) throw new HttpError(404, "not_found", "No such account.");
    q.adminDel.run(a.id);
    if (audit) audit.record({ actor: rc.account, action: "arp.admin.remove", target: a, subject: "central ARP", detail: null });
    rc.json(200, { ok: true });
  }));

  router.get("/api/presence/arp/log", siteAdmin(async (req, res, rc) => {
    const p = new URL(req.url, "http://x").searchParams;
    const name = p.get("account");
    const a = name ? accounts.getByUsername(name) : null;
    if (name && !a) throw new HttpError(404, "not_found", "No such account.");
    const id = a ? a.id : null;
    const action = p.get("action") || null;
    const character = p.get("character") ? Number(p.get("character")) : null;
    if (character !== null && !Number.isSafeInteger(character)) throw new HttpError(400, "bad_request", "character: its id.");
    const since = timeParam(p.get("since"), "since");
    const until = timeParam(p.get("until"), "until");
    const max = p.get("limit") ? Number(p.get("limit")) : 200;
    if (!Number.isSafeInteger(max) || max < 1 || max > 1000) throw new HttpError(400, "bad_request", "limit: 1 to 1000.");
    rc.json(200, { ok: true, log: q.logOf.all(id, id, action, action, character, character, since, since, until, until, max).map(logView) });
  }));

  router.get("/api/presence/arp/servers", siteAdmin(async (req, res, rc) => {
    const t = now();
    const rows = new Map();
    for (const r of q.flowAll.all(t - 3600)) rows.set(r.server, { server: r.server, money: r.money, items: r.items, levels: r.levels, blocked: false });
    for (const r of q.serverRows.all()) rows.set(r.server, { ...(rows.get(r.server) || { server: r.server, money: 0, items: 0, levels: 0 }), blocked: r.blocked === 1, reason: r.reason, by: r.by_name, at: iso(r.at) });
    rc.json(200, { ok: true, caps: { money: s.serverMoneyPerHour, items: s.serverItemsPerHour, levels: s.serverLevelsPerHour }, servers: [...rows.values()].map((r) => ({ ...r, name: serverName(r.server) })) });
  }));

  router.put("/api/presence/arp/servers/:server", siteAdmin(async (req, res, rc) => {
    const server = String(rc.params.server || "");
    if (!/^\d{1,3}(\.\d{1,3}){3}:\d{1,5}$/.test(server)) throw new HttpError(400, "bad_request", "server: its ip:port.");
    const body = await rc.body();
    if (typeof body.blocked !== "boolean") throw new HttpError(400, "bad_request", "blocked: true or false.");
    const reason = body.reason === undefined || body.reason === null ? null : cleanText(String(body.reason)).slice(0, 200);
    q.serverPut.run(server, body.blocked ? 1 : 0, reason, rc.account.id, now());
    if (audit) audit.record({ actor: rc.account, action: body.blocked ? "arp.server.block" : "arp.server.unblock", target: null, targetName: server, subject: "central ARP", detail: reason });
    rc.json(200, { ok: true });
  }));

  // ---- live edits by H9's site admins ---------------------------------------------------------------------------------

  // A character as an admin sees it: everything characterView has, its account, and the lease as it is stored, live
  // or run out. data that is not JSON (a hand edit gone wrong) comes back as its text, so it can be seen and put right.
  function adminView(ch, t) {
    const v = characterView({ ...ch, data: "{}" }, t, true);
    try {
      v.data = JSON.parse(ch.data);
    } catch (e) {
      v.data = ch.data;
      v.dataBad = true;
    }
    const owner = accounts.getById(ch.account_id);
    v.account = owner ? owner.username : null;
    v.lease = ch.lease_server ? { server: ch.lease_server, name: serverName(ch.lease_server), seconds: ch.lease_until - t, live: ch.lease_until >= t } : null;
    v.created = iso(ch.created_at);
    return v;
  }

  function characterById(raw) {
    const id = /^\d{1,15}$/.test(String(raw)) ? Number(raw) : null;
    const ch = id ? q.byId.get(id) : null;
    if (!ch) throw new HttpError(404, "not_found", "No such character.");
    return ch;
  }

  // One admin change: arp_log ("admin_edit", the admin, what, before and after) and the audit log.
  function adminRecord(admin, ch, what, before, after, extra = {}) {
    const owner = ch ? accounts.getById(ch.account_id) : null;
    const detail = { by: admin.username, what, ...extra, before, after };
    q.logAdd.run(ch ? ch.account_id : null, ch ? ch.id : null, null, "admin_edit", JSON.stringify(detail), now());
    if (audit) audit.record({ actor: admin, action: "arp.character." + what, target: owner, subject: "central ARP character " + (ch ? ch.id + " (" + ch.name + ")" : ""),
      detail: JSON.stringify({ ...extra, before, after }) });
  }

  router.get("/api/presence/arp/admin/characters", siteAdmin(async (req, res, rc) => {
    const text = String(rc.query.get("q") || "").trim().slice(0, 64);
    const t = now();
    const like = "%" + text.replace(/[\\%_]/g, (c) => "\\" + c) + "%";
    const rows = text ? q.find.all(like, like) : q.recent.all();
    rc.json(200, { ok: true, characters: rows.map((ch) => {
      const v = characterView(ch, t, false);
      return { id: ch.id, account: ch.username, ...v, lease: ch.lease_server ? { server: ch.lease_server, name: serverName(ch.lease_server), seconds: ch.lease_until - t, live: ch.lease_until >= t } : null };
    }) });
  }));

  router.get("/api/presence/arp/admin/characters/:id", siteAdmin(async (req, res, rc) => {
    const ch = characterById(rc.params.id);
    const t = now();
    rc.json(200, { ok: true, character: adminView(ch, t), log: q.logOf.all(null, null, null, null, ch.id, ch.id, null, null, null, null, 100).map(logView) });
  }));

  router.put("/api/presence/arp/admin/characters/:id", siteAdmin(async (req, res, rc) => {
    const body = await rc.body({ maxBytes: s.dataMax * 2 + 4096 });
    let out;
    tx(() => {
      const ch = characterById(rc.params.id);
      const t = now();
      if (!Number.isSafeInteger(body.rev)) throw new HttpError(400, "bad_request", "rev: the character's rev you read.");
      const money = body.money === undefined ? ch.money : body.money;
      const bank = body.bank === undefined ? ch.bank : body.bank;
      if (!whole(money, s.moneyMax) || !owing(bank, s.moneyMax)) throw new HttpError(400, "bad_money", "money: a whole number from 0 to " + s.moneyMax + "; bank: the same, or a debt as large.");
      let data = ch.data;
      if (body.data !== undefined) {
        if (!body.data || typeof body.data !== "object" || Array.isArray(body.data)) throw new HttpError(400, "bad_data", "data: a JSON object.");
        data = JSON.stringify(body.data);
        if (Buffer.byteLength(data) > s.dataMax) throw new HttpError(413, "too_large", "data: at most " + s.dataMax + " bytes.");
      }
      const name = body.name === undefined ? ch.name : body.name;
      if (typeof name !== "string" || !NAME.test(name) || name.trim() !== name) throw new HttpError(400, "bad_name", "A name is 1 to 32 printable ASCII characters.");
      if (body.rev !== ch.rev) {
        out = { status: 409, body: { error: "conflict", message: "Changed since you read it (a save, or another admin): read it again.", character: adminView(ch, t) } };
        return;
      }
      const before = {};
      const after = {};
      if (money !== ch.money) { before.money = ch.money; after.money = money; }
      if (bank !== ch.bank) { before.bank = ch.bank; after.bank = bank; }
      if (data !== ch.data) { before.data = ch.data; after.data = data; }
      if (name !== ch.name) { before.name = ch.name; after.name = name; }
      if (!Object.keys(after).length) {
        out = { status: 200, body: { ok: true, changed: false, character: adminView(ch, t) } };
        return;
      }
      q.put.run(money, bank, data, t, ch.id, ch.rev);
      q.rename.run(name, ch.id);
      q.edited.run(ch.id);
      const live = leasedBy(ch, t);
      adminRecord(rc.account, ch, "edit", before, after, { rev: ch.rev, live });
      out = { status: 200, body: { ok: true, changed: true, live, character: adminView(q.byId.get(ch.id), t) } };
    });
    rc.json(out.status, out.body);
  }));

  router.put("/api/presence/arp/admin/containers/:id/items", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    let out;
    tx(() => {
      const id = /^\d{1,15}$/.test(String(rc.params.id)) ? Number(rc.params.id) : null;
      const k = id ? q.container.get(id) : null;
      if (!k) throw new HttpError(404, "no_container", "No such container.");
      if (!Number.isSafeInteger(body.rev)) throw new HttpError(400, "bad_request", "rev: the container's rev you read.");
      const item = String(body.item || "");
      if (!ITEM.test(item)) throw new HttpError(400, "bad_item", "An item name is 1 to 48 printable ASCII characters.");
      if (!whole(body.num, s.itemMax)) throw new HttpError(400, "bad_count", "num: 0 (take it out) to " + s.itemMax + ".");
      const t = now();
      if (body.rev !== k.rev) {
        out = { status: 409, body: { error: "conflict", message: "Changed since you read it: read it again.", container: containerView(k) } };
        return;
      }
      const have = (q.itemGet.get(k.id, item) || { num: 0 }).num;
      if (have === body.num) {
        out = { status: 200, body: { ok: true, changed: false, container: containerView(k) } };
        return;
      }
      if (!have && q.kinds.get(k.id).n >= s.itemKinds) throw new HttpError(413, "too_many_kinds", "That container holds " + s.itemKinds + " kinds already.");
      if (body.num === 0) q.itemDel.run(k.id, item);
      else q.itemPut.run(k.id, item, body.num);
      q.containerBump.run(k.id, k.rev);
      const ch = k.character_id !== null ? q.byId.get(k.character_id) : null;
      if (ch) {
        q.charBump.run(t, ch.id);
        q.edited.run(ch.id);
      }
      const live = ch ? leasedBy(ch, t) : null;
      adminRecord(rc.account, ch, "items", { [item]: have }, { [item]: body.num }, { container: k.id, kind: k.kind, live });
      out = { status: 200, body: { ok: true, changed: true, live, container: containerView(q.container.get(k.id)), rev: ch ? q.byId.get(ch.id).rev : null } };
    });
    rc.json(out.status, out.body);
  }));

  router.post("/api/presence/arp/admin/characters/:id/release", siteAdmin(async (req, res, rc) => {
    let out;
    tx(() => {
      const ch = characterById(rc.params.id);
      const t = now();
      if (!ch.lease_server) {
        out = { ok: true, released: false, character: adminView(ch, t) };
        return;
      }
      q.unlease.run(ch.id);
      adminRecord(rc.account, ch, "release", { server: ch.lease_server, seconds: ch.lease_until - t, live: ch.lease_until >= t }, null);
      out = { ok: true, released: true, character: adminView(q.byId.get(ch.id), t) };
    });
    rc.json(200, out);
  }));

  router.delete("/api/presence/arp/admin/characters/:id", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    tx(() => {
      const ch = characterById(rc.params.id);
      const t = now();
      if (String(body.name || "") !== ch.name) throw new HttpError(400, "confirm", "Type the character's name to delete it.");
      const holder = leasedBy(ch, t);
      if (holder) throw new HttpError(409, "in_play", "That character is in play on " + serverName(holder) + ": force release it first.", { body: { server: holder, seconds: ch.lease_until - t } });
      adminRecord(rc.account, ch, "delete", { slot: ch.slot, name: ch.name, money: ch.money, bank: ch.bank, ...kept(ch) }, null);
      q.remove.run(ch.id);
    });
    factions.heirs();
    rc.json(200, { ok: true });
  }));

  // ---- the settings file ----------------------------------------------------------------------------------------------

  router.get("/api/presence/arp/settings", siteAdmin(async (req, res, rc) => {
    rc.json(200, { ok: true, ...live.view() });
  }));

  // { settings: { key: value } }: what arp-settings.json is to set, the whole of it (a key left out falls back to
  // moduleSettings and the defaults). In force at once.
  router.put("/api/presence/arp/settings", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    if (!live.file) throw new HttpError(503, "no_data_dir", "This service has no data folder for arp-settings.json.");
    const before = live.view().fileSettings;
    let file;
    try {
      file = live.write(body.settings);
    } catch (e) {
      if (e.code) throw e;
      throw new HttpError(400, "bad_settings", e.message + ".");
    }
    if (audit) audit.record({ actor: rc.account, action: "arp.settings.set", target: null, targetName: ARP_SETTINGS_FILE, subject: "central ARP",
      detail: JSON.stringify({ before, after: file }) });
    rc.json(200, { ok: true, ...live.view() });
  }));

  // ---- upkeep -------------------------------------------------------------------------------------------------------

  function sweep() {
    live.refresh();
    try {
      factions.heirs();
      travel.sweep(now());
      deaths.sweep(now());
      space.sweep(now());
      follow.sweep(now());
      q.logPrune.run(now() - s.logDays * 86400);
      q.flowPrune.run(now() - 7200);
    } catch (e) {
      log.warn("arp.sweep_failed", { message: e.message });
    }
  }

  return { settings: s, settingsFile: live, sweep, flagsOf };
}
