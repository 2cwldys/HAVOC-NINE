// arpcheck.js -- H9's site admins look the central roleplay store (arp.js) over for faults, and put them right. The window for
// it is tools\central_debug.
//
//   GET    /api/presence/arp/admin/check                        every fault there is: { problems: [{ kind, key, level, what, fix, see }], looked }
//   POST   /api/presence/arp/admin/check/fix                    { kind, key }   looked for again first, and then put right in one step
//   GET    /api/presence/arp/admin/tables                       the store's tables, with their columns and how many rows each has
//   GET    /api/presence/arp/admin/tables/:table?column=&value=&offset=   200 of its rows, the newest first
//   DELETE /api/presence/arp/admin/tables/:table/:row           a row of the tables in LOOSE
//   POST   /api/presence/arp/admin/owed                         { member, amount, why }   money that comes into the bank account when the character is loaded next
//   DELETE /api/presence/arp/admin/flow/:server                 the server's last hour counts as nothing for its caps
//   GET    /api/presence/arp/admin/gains?hours=24               who gained the most, after the log
//   GET    /api/presence/arp/admin/characters/:id/past?log=<id>   money and items as they were before that row of the log
//   POST   /api/presence/arp/admin/characters/:id/past          { log, rev }   puts them back
//   POST   /api/presence/arp/admin/log/:id/back                 a deleted character, from the row of its deletion
//
// level: "fault" is something the store never does by itself, "notice" something to know of. see: what it is about, as
// { character }, { ship }, { faction } or { server }. A fix that would change a ship while a server has it is refused: that
// server's memory of the ship would write over it. Every change is in arp_log as "admin_edit" and in the audit log.

import { deedName } from "./arpships.js";
import { SPACE } from "./arpspace.js";

const DAY = 86400, ROWS = 200, GAIN_ROWS = 200000, SILENT_DAYS = 7;
const DEED = /^Ship Deed H9-\d{4,9}$/;
const MEMBER = /^[ac][1-9]\d{0,14}$/;
const LOOSE = ["arp_owed", "arp_ship_guests", "arp_boarding", "arp_trips", "arp_ports", "arp_faction_invites", "arp_ship_off"];
// a row of these is nothing without what it belongs to
const PARTS = [...LOOSE, "arp_containers", "arp_items", "arp_faction_ranks", "arp_faction_members", "arp_ship_crew", "arp_ship_cargo", "arp_ship_deeds", "arp_trip_riders"];

export function createArpCheck(c) {
  const { db, router, tx, HttpError, s, q, accounts, now, iso, whole, record, siteAdmin, audit, leasedBy, serverName, listenOwner, factions, ships, desk, rise, ITEM } = c;
  const all = (sql, ...a) => db.prepare(sql).all(...a);
  const get = (sql, ...a) => db.prepare(sql).get(...a);
  const run = (sql, ...a) => db.prepare(sql).run(...a);
  const bad = (message) => new HttpError(400, "bad_request", message);
  const number = (raw) => (/^[1-9]\d{0,14}$/.test(String(raw)) ? Number(raw) : 0);

  function log(admin, what, about, detail) {
    record(about.character ? { id: about.account || null } : null, about.character ? { id: about.character } : null, null, "admin_edit", { by: admin.username, what, ...about, ...detail });
    if (audit) audit.record({ actor: admin, action: "arp." + what.replace(/ /g, "."), target: null, subject: "central ARP " + Object.entries(about).map((x) => x.join(" ")).join(", "), detail: JSON.stringify(detail).slice(0, 4000) });
  }

  // ---- what can be wrong --------------------------------------------------------------------------------------------

  // The character changes, and a server that plays it loads it again
  function touch(id, t) {
    q.charBump.run(t, id);
    q.edited.run(id);
  }

  function parsed(text) {
    try {
      const v = JSON.parse(text);
      return v && typeof v === "object" && !Array.isArray(v) ? v : null;
    } catch (e) {
      return null;
    }
  }

  // Whether a ship's owner or crew member is somebody
  function there(member) {
    const id = Number(String(member).replace(/^\D+/, ""));
    if (member[0] === "c") return !!q.byId.get(id);
    if (member[0] === "a") return !!accounts.getById(id);
    return !!get("SELECT 1 FROM arp_factions WHERE id = ? AND gone = 0", id);
  }

  const shipRows = (where, ...a) => all("SELECT * FROM arp_ships s WHERE state < 8 AND " + where + " ORDER BY id", ...a);
  const shipIs = (sh) => "Ship " + sh.id + ", " + sh.name;
  const charIs = (ch) => ch.name + " (character " + ch.id + ")";

  // A ship nobody has now; what its last server read is out of date after the change
  function shipChange(sh, t, fn) {
    const holder = leasedBy(sh, t);
    if (holder) throw new HttpError(409, "held", sh.name + " is on " + serverName(holder) + ": call it in first (Ships), then put this right.");
    fn();
    desk.shipDone(sh.id, t);
    ships.left(sh.id);
  }

  const stash = (sh, t) => shipChange(sh, t, () => desk.shipStash(sh.id));
  const ship = (sh) => ({ key: String(sh.id), see: { ship: sh.id }, row: sh });
  const character = (ch) => ({ key: String(ch.id), see: { character: ch.id, account: ch.account_id }, row: ch });

  const CHECKS = [
    // characters
    { kind: "character data", level: "fault", fix: "Empty the data. What is there now goes into the log.",
      find: () => all("SELECT * FROM arp_characters ORDER BY id").filter((ch) => !parsed(ch.data)).map((ch) => ({ ...character(ch), what: charIs(ch) + ": the data is not a JSON object, and no server can load it." })),
      mend: (x, t) => { q.dataPut.run("{}", x.row.id); touch(x.row.id, t); return { data: x.row.data }; } },
    { kind: "character containers", level: "fault", fix: "Give it an empty one.",
      find: () => all(`SELECT c.*, k.kind FROM arp_characters c JOIN (SELECT 'inventory' AS kind UNION SELECT 'bank') k
        WHERE NOT EXISTS (SELECT 1 FROM arp_containers x WHERE x.character_id = c.id AND x.kind = k.kind) ORDER BY c.id`).map((ch) => ({ ...character(ch), key: ch.id + " " + ch.kind, what: charIs(ch) + " has no " + ch.kind + "." })),
      mend: (x, t) => { q.containerAdd.run(x.row.kind, x.row.id, "", t); touch(x.row.id, t); return { kind: x.row.kind }; } },
    { kind: "character containers twice", level: "fault", fix: "Put everything into the first one.",
      find: () => all(`SELECT c.*, k.kind, count(*) AS n, min(k.id) AS first FROM arp_characters c JOIN arp_containers k ON k.character_id = c.id AND k.kind IN ('inventory', 'bank')
        GROUP BY c.id, k.kind HAVING count(*) > 1 ORDER BY c.id`).map((ch) => ({ ...character(ch), key: ch.id + " " + ch.kind, what: charIs(ch) + " has " + ch.n + " containers of the kind " + ch.kind + "." })),
      mend(x, t) {
        const moved = {};
        for (const k of q.containersOf.all(x.row.id)) {
          if (k.kind !== x.row.kind || k.id === x.row.first) continue;
          for (const i of q.items.all(k.id)) {
            q.itemPut.run(x.row.first, i.item, Math.min(s.itemMax, (q.itemGet.get(x.row.first, i.item) || { num: 0 }).num + i.num));
            moved[i.item] = (moved[i.item] || 0) + i.num;
          }
          run("DELETE FROM arp_containers WHERE id = ?", k.id);
        }
        q.containerBump.run(x.row.first, q.container.get(x.row.first).rev);
        touch(x.row.id, t);
        return { kind: x.row.kind, into: x.row.first, moved };
      } },
    { kind: "two in play", level: "fault", fix: "End the hold of this one. Its server loses what it has not saved.",
      find: (t) => all(`SELECT c.*, o.name AS other FROM arp_characters c JOIN arp_characters o ON o.account_id = c.account_id AND o.id <> c.id AND o.lease_until >= ? AND o.lease_server IS NOT NULL
        WHERE c.lease_until >= ? AND c.lease_server IS NOT NULL AND (c.lease_until < o.lease_until OR (c.lease_until = o.lease_until AND c.id < o.id)) GROUP BY c.id ORDER BY c.id`, t, t)
        .map((ch) => ({ ...character(ch), what: charIs(ch) + " is in play on " + serverName(ch.lease_server) + ", and " + ch.other + " of the same account is in play too." })),
      mend: (x) => { q.unlease.run(x.row.id); return { server: x.row.lease_server }; } },
    { kind: "old hold", level: "notice", fix: "End the hold.",
      find: (t) => all("SELECT * FROM arp_characters WHERE lease_server IS NOT NULL AND lease_until < ? ORDER BY id", t - DAY)
        .map((ch) => ({ ...character(ch), what: charIs(ch) + ": " + serverName(ch.lease_server) + " never let it go, " + Math.floor((t - ch.lease_until) / DAY) + " days ago. It can be played elsewhere; that server could still save it." })),
      mend: (x) => { q.unlease.run(x.row.id); return { server: x.row.lease_server }; } },
    { kind: "over the limit", level: "notice", fix: null,
      find: () => all("SELECT * FROM arp_characters WHERE money > ? OR bank > ? OR bank < ? ORDER BY id", s.moneyMax, s.moneyMax, -s.moneyMax)
        .map((ch) => ({ ...character(ch), what: charIs(ch) + " has more than moneyMax allows (wallet " + ch.money + ", bank " + ch.bank + "): its saves are refused until you change that." })) },
    { kind: "item", level: "fault", fix: "Take it out.",
      find: () => all("SELECT i.rowid AS row, i.*, k.character_id, k.kind FROM arp_items i JOIN arp_containers k ON k.id = i.container_id ORDER BY i.rowid").filter((i) => !ITEM.test(i.item) || i.num > s.itemMax)
        .map((i) => ({ key: String(i.row), see: i.character_id ? { character: i.character_id } : {}, row: i, what: "Container " + i.container_id + " (" + i.kind + (i.character_id ? " of character " + i.character_id : "") + ") has " + i.num + " of " + JSON.stringify(i.item) + ": no server can save that." })),
      mend(x, t) {
        q.itemDel.run(x.row.container_id, x.row.item);
        q.containerBump.run(x.row.container_id, q.container.get(x.row.container_id).rev);
        if (x.row.character_id) touch(x.row.character_id, t);
        return { container: x.row.container_id, item: x.row.item, num: x.row.num };
      } },

    // ships
    { kind: "ship without its owner", level: "fault", fix: "Let its crew claim it for " + "ckClaimHours" + ". If nobody does, it is removed with all that is in it. To keep it, give it an owner (Ships).",
      find: () => shipRows("owner <> '' AND claim_until IS NULL").filter((sh) => !there(sh.owner)).map((sh) => ({ ...ship(sh), what: shipIs(sh) + ": its owner " + sh.owner_name + " (" + sh.owner + ") does not exist any more." })),
      mend: (x, t) => shipChange(x.row, t, () => run("UPDATE arp_ships SET claim_until = ? WHERE id = ?", t + s.ckClaimHours * 3600, x.row.id)) },
    { kind: "ship's owner renamed", level: "notice", fix: "Write the new name on it.",
      find: () => all("SELECT s.*, c.name AS now_name FROM arp_ships s JOIN arp_characters c ON s.owner = 'c' || c.id WHERE s.state < 8 AND s.owner_name <> c.name ORDER BY s.id")
        .map((sh) => ({ ...ship(sh), what: shipIs(sh) + " says it is " + sh.owner_name + "'s. That character is called " + sh.now_name + " now." })),
      mend: (x, t) => { shipChange(x.row, t, () => run("UPDATE arp_ships SET owner_name = ? WHERE id = ?", x.row.now_name, x.row.id)); return { before: x.row.owner_name, after: x.row.now_name }; } },
    { kind: "crew that is gone", level: "notice", fix: "Take them off the crew.",
      find: () => all("SELECT s.*, w.member, w.name AS who FROM arp_ship_crew w JOIN arp_ships s ON s.id = w.ship_id WHERE s.state < 8 ORDER BY s.id, w.member").filter((w) => !there(w.member))
        .map((w) => ({ ...ship(w), key: w.id + " " + w.member, what: shipIs(w) + ": " + w.who + " (" + w.member + ") is in its crew and does not exist any more." })),
      mend: (x, t) => { shipChange(x.row, t, () => run("DELETE FROM arp_ship_crew WHERE ship_id = ? AND member = ?", x.row.id, x.row.member)); return { member: x.row.member, name: x.row.who }; } },
    { kind: "two ships in a bay", level: "fault", fix: "Stash this one. Its owner brings it out again at any spacedock.",
      find: () => all(`SELECT s.*, o.name AS other FROM arp_ships s JOIN arp_ships o ON o.server = s.server AND o.map = s.map AND o.bay = s.bay AND o.id <> s.id AND o.state IN (1, 2)
        WHERE s.state IN (1, 2) AND s.map <> ? AND s.bay > 0 AND (s.lease_server IS NULL AND o.lease_server IS NOT NULL OR (s.lease_server IS NULL) = (o.lease_server IS NULL) AND s.id > o.id) GROUP BY s.id ORDER BY s.id`, SPACE)
        .map((sh) => ({ ...ship(sh), what: shipIs(sh) + " and " + sh.other + " are both in bay " + sh.bay + " of " + serverName(sh.server) + " (" + sh.map + ")." })),
      mend: (x, t) => stash(x.row, t) },
    { kind: "ship at no port", level: "fault", fix: "Stash it. Its owner brings it out again at any spacedock.",
      find: () => shipRows("state IN (1, 2) AND map <> ? AND server IS NULL", SPACE).map((sh) => ({ ...ship(sh), what: shipIs(sh) + " is docked, and no server is named." })),
      mend: (x, t) => stash(x.row, t) },
    { kind: "ship at a silent port", level: "notice", fix: "Stash it. Its owner brings it out again at any spacedock.",
      find: (t) => all(`SELECT s.*, p.at AS heard FROM arp_ships s LEFT JOIN arp_ports p ON p.server = s.server
        WHERE s.state IN (1, 2) AND s.map <> ? AND s.server IS NOT NULL AND (s.lease_until IS NULL OR s.lease_until < ?) AND s.updated_at < ? AND (p.at IS NULL OR p.at < ?) ORDER BY s.id`, SPACE, t, t - SILENT_DAYS * DAY, t - SILENT_DAYS * DAY)
        .map((sh) => ({ ...ship(sh), what: shipIs(sh) + " is docked at " + serverName(sh.server) + ", and that server has not been heard of for " + (sh.heard ? Math.floor((t - sh.heard) / DAY) : "more than " + SILENT_DAYS) + " days." })),
      mend: (x, t) => stash(x.row, t) },
    { kind: "deed", level: "fault", fix: "Make a new deed. All until now are void; the new one is in the owner's inventory.",
      find() {
        const where = new Map();
        for (const i of all("SELECT item, num FROM arp_items WHERE item LIKE 'Ship Deed H9-%' UNION ALL SELECT item, num FROM arp_ship_cargo WHERE item LIKE 'Ship Deed H9-%'")) where.set(i.item, (where.get(i.item) || 0) + i.num);
        const out = [];
        for (const sh of shipRows("deed IS NOT NULL OR owner <> ''")) {
          const valid = all("SELECT num FROM arp_ship_deeds WHERE ship_id = ? AND valid = 1", sh.id).map((d) => d.num);
          const copies = valid.reduce((n, d) => n + (where.get(deedName(d)) || 0), 0);
          const why = valid.length === 0 ? "has no valid deed" : valid.length > 1 ? "has " + valid.length + " valid deeds" : valid[0] !== sh.deed ? "names another deed than the valid one" : copies > 1 ? "has a deed that is there " + copies + " times" : null;
          if (why) out.push({ ...ship(sh), what: shipIs(sh) + " " + why + "." });
        }
        return out;
      },
      mend(x, t) {
        let d;
        shipChange(x.row, t, () => { d = desk.deed(x.row, t); });
        return { before: x.row.deed ? deedName(x.row.deed) : null, after: d.deed, given: d.given };
      } },
    { kind: "ship's numbers", level: "fault", fix: "Set them to 0.",
      find: () => shipRows("(fuel < 0 OR price < 0)").map((sh) => ({ ...ship(sh), what: shipIs(sh) + ": fuel " + sh.fuel + ", price " + sh.price + "." })),
      mend: (x, t) => { shipChange(x.row, t, () => run("UPDATE arp_ships SET fuel = max(fuel, 0), price = max(price, 0) WHERE id = ?", x.row.id)); return { fuel: x.row.fuel, price: x.row.price }; } },
    { kind: "trip that never ended", level: "notice", fix: null,
      find: (t) => all("SELECT t.*, s.name FROM arp_trips t JOIN arp_ships s ON s.id = t.ship_id WHERE t.until < ? ORDER BY t.ship_id", t - 3600)
        .map((r) => ({ key: String(r.ship_id), see: { ship: r.ship_id }, what: "Ship " + r.ship_id + ", " + r.name + ", flew from " + serverName(r.from_server) + " to " + serverName(r.to_server) + ", and nobody took it over there. Its owner can board it from the menu, or recall it." })) },

    // factions
    { kind: "faction's leader", level: "fault", fix: "One leads: of several the one who joined first, of none who stands highest. Without members it ends.",
      find: () => all(`SELECT f.*, (SELECT count(*) FROM arp_faction_members m WHERE m.faction_id = f.id AND m.rank = 0) AS n FROM arp_factions f WHERE f.gone = 0 ORDER BY f.id`).filter((f) => f.n !== 1)
        .map((f) => ({ key: String(f.id), see: { faction: f.id }, row: f, what: f.name + " has " + (f.n ? f.n + " leaders." : "no leader.") })),
      mend(x, t) {
        if (!x.row.n) return { after: "heirs" }; // below, once this step is written
        const [first, ...rest] = all("SELECT character_id FROM arp_faction_members WHERE faction_id = ? AND rank = 0 ORDER BY joined_at, character_id", x.row.id);
        for (const m of rest) run("UPDATE arp_faction_members SET rank = 1 WHERE character_id = ?", m.character_id);
        desk.factionTouch(x.row.id, t);
        return { leader: "c" + first.character_id, down: rest.map((m) => "c" + m.character_id) };
      },
      then: () => factions.heirs() },
    { kind: "faction's ranks", level: "fault", fix: "Number them from 0 again; a faction with fewer than 2 gets the ranks of a new one.",
      find: () => all(`SELECT f.*, count(r.pos) AS n, max(r.pos) AS top FROM arp_factions f LEFT JOIN arp_faction_ranks r ON r.faction_id = f.id WHERE f.gone = 0 GROUP BY f.id ORDER BY f.id`).filter((f) => f.n < 2 || f.top !== f.n - 1)
        .map((f) => ({ key: String(f.id), see: { faction: f.id }, row: f, what: f.name + " has " + f.n + " ranks" + (f.n > 1 ? ", and their numbers have gaps." : ".") })),
      mend(x, t) {
        const old = all("SELECT pos, name, rights, pay FROM arp_faction_ranks WHERE faction_id = ? ORDER BY pos", x.row.id);
        if (old.length < 2) factions.books.putRanks(x.row.id, factions.books.FIRST.map((r) => ({ pay: 0, ...r })));
        else {
          for (const [i, r] of old.entries()) run("UPDATE arp_faction_members SET rank = ? WHERE faction_id = ? AND rank = ?", i, x.row.id, r.pos);
          factions.books.putRanks(x.row.id, old);
        }
        desk.factionTouch(x.row.id, t);
        return { before: old.map((r) => [r.pos, r.name]) };
      } },
    { kind: "member's rank", level: "fault", fix: "Give the lowest rank.",
      find: () => all(`SELECT m.*, f.name AS faction, c.name, (SELECT max(pos) FROM arp_faction_ranks r WHERE r.faction_id = f.id) AS low FROM arp_faction_members m JOIN arp_factions f ON f.id = m.faction_id AND f.gone = 0
        JOIN arp_characters c ON c.id = m.character_id ORDER BY m.character_id`).filter((m) => m.low > 0 && (m.rank < 0 || !get("SELECT 1 FROM arp_faction_ranks WHERE faction_id = ? AND pos = ?", m.faction_id, m.rank)))
        .map((m) => ({ key: String(m.character_id), see: { faction: m.faction_id, character: m.character_id }, row: m, what: m.name + " has rank " + m.rank + " in " + m.faction + ", and there is no such rank." })),
      mend: (x, t) => { run("UPDATE arp_faction_members SET rank = ? WHERE character_id = ?", x.row.low, x.row.character_id); desk.factionTouch(x.row.faction_id, t); return { rank: [x.row.rank, x.row.low] }; } },
    { kind: "member of nothing", level: "fault", fix: "Take the membership away.",
      find: () => all("SELECT m.*, f.name AS faction, c.name FROM arp_faction_members m JOIN arp_factions f ON f.id = m.faction_id AND f.gone = 1 JOIN arp_characters c ON c.id = m.character_id ORDER BY m.character_id")
        .map((m) => ({ key: String(m.character_id), see: { faction: m.faction_id, character: m.character_id }, row: m, what: m.name + " is in " + m.faction + ", which has ended." })),
      mend: (x, t) => { run("DELETE FROM arp_faction_members WHERE character_id = ?", x.row.character_id); touch(x.row.character_id, t); } },

    // the rest
    { kind: "owed to nobody", level: "notice", fix: "Strike it out.",
      find: () => all("SELECT * FROM arp_owed ORDER BY id").filter((o) => !there(o.member) && !(o.member[0] === "c" && get("SELECT 1 FROM arp_graves WHERE character_id = ? AND restored_at IS NULL", Number(o.member.slice(1)))))
        .map((o) => ({ key: String(o.id), see: {}, row: o, what: o.amount + " credits are owed to " + o.member + " (" + o.why + "), who does not exist any more." })),
      mend: (x) => { run("DELETE FROM arp_owed WHERE id = ?", x.row.id); return { member: x.row.member, amount: x.row.amount, why: x.row.why }; } },
    { kind: "grave", level: "fault", fix: null,
      find: () => all("SELECT id, name, kept FROM arp_graves ORDER BY id").filter((g) => !parsed(g.kept)).map((g) => ({ key: String(g.id), see: {}, what: "The grave of " + g.name + " (" + g.id + ") cannot be read: that character cannot be brought back." })) },
    { kind: "server", level: "notice", fix: null,
      find(t) {
        const out = all("SELECT * FROM arp_servers WHERE blocked = 1 ORDER BY server").map((r) => ({ key: r.server, see: { server: r.server }, what: serverName(r.server) + " (" + r.server + ") is blocked" + (r.reason ? ": " + r.reason : "") + "." }));
        for (const r of q.flowAll.all(t - 3600)) {
          const own = listenOwner(r.server);
          for (const [what, cap] of [["money", own ? s.ownMoneyPerHour : s.serverMoneyPerHour], ["items", own ? s.ownItemsPerHour : s.serverItemsPerHour], ["levels", own ? s.ownLevelsPerHour : s.serverLevelsPerHour]])
            if (cap > 0 && r[what] >= cap * 0.8) out.push({ key: r.server + " " + what, see: { server: r.server }, what: serverName(r.server) + " (" + r.server + ") made " + r[what] + " " + what + " in the last hour. At " + cap + " its saves are refused." });
        }
        return out;
      } },
    { kind: "row without its owner", level: "fault", fix: "Remove the row.",
      find: () => names().flatMap((table) => all("PRAGMA foreign_key_check(" + table + ")")).filter((f) => f.rowid !== null && PARTS.includes(f.table))
        .map((f) => ({ key: f.table + " " + f.rowid, see: {}, row: f, what: "Row " + f.rowid + " of " + f.table + " belongs to something in " + f.parent + " that is not there." })),
      mend(x) {
        const row = get("SELECT * FROM " + x.row.table + " WHERE rowid = ?", x.row.rowid);
        run("DELETE FROM " + x.row.table + " WHERE rowid = ?", x.row.rowid);
        return { table: x.row.table, row };
      } },
    { kind: "damaged table", level: "fault", fix: null,
      find: () => names().flatMap((table) => all("PRAGMA quick_check(" + table + ")").map((r) => String(Object.values(r)[0])).filter((v) => v !== "ok").slice(0, 3)
        .map((v, i) => ({ key: table + " " + i, see: {}, what: table + ": " + v + ". The file itself is damaged: bring back a backup of the site." }))) },
  ];

  const problem = (k, x) => ({ kind: k.kind, key: x.key, level: k.level, what: x.what, fix: k.fix ? k.fix.replace("ckClaimHours", s.ckClaimHours + " hours") : null, see: x.see });

  router.get("/api/presence/arp/admin/check", siteAdmin(async (req, res, rc) => {
    const t = now();
    const problems = [];
    for (const k of CHECKS) {
      try {
        for (const x of k.find(t)) problems.push(problem(k, x));
      } catch (e) {
        problems.push({ kind: k.kind, key: "", level: "fault", what: "This could not be looked at: " + e.message, fix: null, see: {} });
      }
    }
    const n = (sql) => get(sql).n;
    rc.json(200, { ok: true, at: iso(t), problems: problems.sort((a, b) => (a.level === "fault" ? 0 : 1) - (b.level === "fault" ? 0 : 1)),
      looked: { checks: CHECKS.map((k) => k.kind), characters: n("SELECT count(*) AS n FROM arp_characters"), ships: n("SELECT count(*) AS n FROM arp_ships WHERE state < 8"), factions: n("SELECT count(*) AS n FROM arp_factions WHERE gone = 0"),
        items: n("SELECT COALESCE(SUM(num), 0) AS n FROM arp_items"), money: n("SELECT COALESCE(SUM(money + bank), 0) AS n FROM arp_characters") } });
  }));

  router.post("/api/presence/arp/admin/check/fix", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const k = CHECKS.find((x) => x.kind === body.kind);
    if (!k) throw bad("kind: one of the checks.");
    if (!k.fix) throw new HttpError(409, "no_fix", "There is no fix for that by itself.");
    const t = now();
    let x;
    tx(() => {
      x = k.find(t).find((y) => y.key === String(body.key));
      if (!x) throw new HttpError(404, "not_there", "That is not there any more: check again.");
      log(rc.account, "fix", x.see, { fault: k.kind, found: x.what, ...(k.mend(x, t) || {}) });
    });
    if (k.then) k.then();
    rc.json(200, { ok: true, fixed: problem(k, x) });
  }));

  // ---- the tables ---------------------------------------------------------------------------------------------------

  const names = () => all("SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE 'arp\\_%' ESCAPE '\\' ORDER BY name").map((r) => r.name);

  function tableOf(raw) {
    const table = names().find((n) => n === raw);
    if (!table) throw new HttpError(404, "not_found", "No such table.");
    return table;
  }

  const columns = (table) => all("PRAGMA table_info(" + table + ")").map((r) => r.name);

  router.get("/api/presence/arp/admin/tables", siteAdmin(async (req, res, rc) => {
    rc.json(200, { ok: true, tables: names().map((name) => ({ name, rows: get("SELECT count(*) AS n FROM " + name).n, columns: columns(name), loose: LOOSE.includes(name) })) });
  }));

  // value: what the column is, or with a * what it begins with, ends with or has in it
  router.get("/api/presence/arp/admin/tables/:table", siteAdmin(async (req, res, rc) => {
    const table = tableOf(rc.params.table);
    const cols = columns(table);
    const column = rc.query.get("column") || "";
    const value = String(rc.query.get("value") || "").slice(0, 200);
    const offset = Number(rc.query.get("offset") || 0);
    if (column && !cols.includes(column)) throw bad("column: one of " + cols.join(", ") + ".");
    if (!whole(offset, 1e9)) throw bad("offset: how many rows to pass over.");
    const like = value.replace(/[\\%_]/g, (x) => "\\" + x).replace(/\*/g, "%");
    const where = column ? " WHERE CAST(" + column + " AS TEXT) LIKE ? ESCAPE '\\'" : "";
    const rows = all("SELECT rowid AS _row, * FROM " + table + where + " ORDER BY rowid DESC LIMIT " + (ROWS + 1) + " OFFSET ?", ...(column ? [like] : []), offset);
    rc.json(200, { ok: true, table, columns: cols, loose: LOOSE.includes(table), more: rows.length > ROWS, rows: rows.slice(0, ROWS).map((r) => [r._row, ...cols.map((n) => r[n])]) });
  }));

  router.delete("/api/presence/arp/admin/tables/:table/:row", siteAdmin(async (req, res, rc) => {
    const table = tableOf(rc.params.table);
    if (!LOOSE.includes(table)) throw new HttpError(409, "not_loose", "The rows of " + table + " are changed on their own page.");
    tx(() => {
      const row = whole(Number(rc.params.row), Number.MAX_SAFE_INTEGER) ? get("SELECT * FROM " + table + " WHERE rowid = ?", Number(rc.params.row)) : null;
      if (!row) throw new HttpError(404, "not_there", "That row is not there any more.");
      run("DELETE FROM " + table + " WHERE rowid = ?", Number(rc.params.row));
      log(rc.account, "row removed", row.ship_id ? { ship: row.ship_id } : {}, { table, row });
    });
    rc.json(200, { ok: true });
  }));

  router.post("/api/presence/arp/admin/owed", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const member = String(body.member || "");
    if (!MEMBER.test(member) || !there(member)) throw new HttpError(404, "not_found", "member: c<character> or a<account> that exists.");
    if (!whole(body.amount, s.moneyMax) || !body.amount) throw bad("amount: 1 to " + s.moneyMax + ".");
    const why = String(body.why || "").trim();
    if (!/^[\x20-\x7e]{1,64}$/.test(why)) throw bad("why: 1 to 64 printable ASCII characters.");
    tx(() => {
      run("INSERT INTO arp_owed (member, amount, why, at) VALUES (?, ?, ?, ?)", member, body.amount, why, now());
      const ch = member[0] === "c" ? q.byId.get(Number(member.slice(1))) : null;
      log(rc.account, "owed", ch ? { character: ch.id, account: ch.account_id } : {}, { member, amount: body.amount, why });
    });
    rc.json(200, { ok: true });
  }));

  router.delete("/api/presence/arp/admin/flow/:server", siteAdmin(async (req, res, rc) => {
    const server = String(rc.params.server || "");
    const was = q.flowOf.get(server, now() - 3600);
    const n = Number(run("DELETE FROM arp_flow WHERE server = ?", server).changes);
    if (n) log(rc.account, "server hour", { server }, { before: was });
    rc.json(200, { ok: true, rows: n });
  }));

  // ---- the log, read for what it says -------------------------------------------------------------------------------

  // What a row of the log says of a character's money and items: { money: [before, after], bank: [before, after], items: { container: { item: difference } } }
  function change(action, d) {
    if (!d) return null;
    if (action === "save" || (action === "admin_edit" && d.what === "past")) return { money: d.money, bank: d.bank, items: d.items || {} };
    if (action === "owed") return { owed: d.amount, items: {} };
    if (action === "admin_edit" && d.what === "edit") {
      const pair = (k) => (d.after && d.after[k] !== undefined ? [d.before[k], d.after[k]] : undefined);
      return { money: pair("money"), bank: pair("bank"), items: {} };
    }
    if (action === "admin_edit" && d.what === "items") return { items: { [d.container]: Object.fromEntries(Object.keys(d.after).map((k) => [k, d.after[k] - (d.before[k] || 0)])) } };
    return null;
  }

  router.get("/api/presence/arp/admin/gains", siteAdmin(async (req, res, rc) => {
    const hours = Number(rc.query.get("hours") || 24);
    if (!whole(hours, 24 * 366) || !hours) throw bad("hours: 1 or more.");
    const who = new Map();
    let read = 0;
    for (const r of db.prepare("SELECT character_id, server, action, detail FROM arp_log WHERE at >= ? AND character_id IS NOT NULL AND action IN ('save', 'owed', 'admin_edit') ORDER BY id DESC LIMIT ?").iterate(now() - hours * 3600, GAIN_ROWS)) {
      read++;
      const v = change(r.action, parsed(r.detail || ""));
      if (!v) continue;
      const w = who.get(r.character_id) || { money: 0, most: 0, items: {}, servers: new Set(), saves: 0 };
      who.set(r.character_id, w);
      const made = (v.money ? v.money[1] - v.money[0] : 0) + (v.bank ? v.bank[1] - v.bank[0] : 0) + (v.owed || 0);
      w.money += made;
      w.most = Math.max(w.most, made);
      w.saves++;
      if (r.server) w.servers.add(r.server);
      for (const diff of Object.values(v.items)) for (const [item, n] of Object.entries(diff)) w.items[item] = (w.items[item] || 0) + n;
    }
    const list = [...who].map(([id, w]) => {
      const ch = q.byId.get(id);
      const a = ch ? accounts.getById(ch.account_id) : null;
      const items = Object.entries(w.items).filter((x) => x[1] > 0).sort((x, y) => y[1] - x[1]);
      return { character: id, name: ch ? ch.name : null, account: a ? a.username : null, money: w.money, most: w.most, saves: w.saves, items: items.reduce((n, x) => n + x[1], 0), top: items.slice(0, 5), servers: [...w.servers].map((x) => serverName(x)) };
    });
    const top = (by) => [...list].sort((x, y) => y[by] - x[by]).slice(0, 100);
    const rows = new Map([...top("money"), ...top("items"), ...top("most")].map((x) => [x.character, x]));
    rc.json(200, { ok: true, hours, read, whole: read < GAIN_ROWS, gains: [...rows.values()].sort((x, y) => y.money - x.money) });
  }));

  // The money and the items of a character before a row of its log: what is there now, and every change since taken back,
  // the newest first. Deeds stay as they are: their ships go by them. What an adventure, the data or a faction changed is not in here.
  function past(ch, from) {
    const row = get("SELECT * FROM arp_log WHERE id = ? AND character_id = ?", from, ch.id);
    if (!row) throw new HttpError(404, "not_found", "log: a row of this character's log.");
    const boxes = new Map(q.containersOf.all(ch.id).map((k) => [k.id, { k, items: new Map(q.items.all(k.id).map((i) => [i.item, i.num])) }]));
    const out = { money: ch.money, bank: ch.bank, rows: 0, others: {} };
    const add = (id, item, n) => {
      const b = boxes.get(Number(id));
      if (b && !DEED.test(item)) b.items.set(item, (b.items.get(item) || 0) + n);
    };
    for (const r of all("SELECT * FROM arp_log WHERE id >= ? AND (character_id = ? OR action = 'move') ORDER BY id DESC", from, ch.id)) {
      const d = parsed(r.detail || "");
      if (r.action === "move") {
        if (!d || (!boxes.has(d.from) && !boxes.has(d.to))) continue;
        add(d.from, d.item, d.num);
        add(d.to, d.item, -d.num);
        out.rows++;
        continue;
      }
      const v = change(r.action, d);
      if (!v) {
        if (!["claim", "release", "create"].includes(r.action)) out.others[r.action] = (out.others[r.action] || 0) + 1;
        continue;
      }
      out.rows++;
      if (v.money) out.money = v.money[0];
      if (v.bank) out.bank = v.bank[0];
      if (v.owed) out.bank -= v.owed;
      for (const [id, diff] of Object.entries(v.items)) for (const [item, n] of Object.entries(diff)) add(id, item, -n);
    }
    out.containers = [...boxes.values()].map(({ k, items }) => {
      const was = new Map(q.items.all(k.id).map((i) => [i.item, i.num]));
      const diff = {};
      for (const [item, n] of items) {
        const then = Math.max(0, Math.min(s.itemMax, n));
        if (then) items.set(item, then);
        else items.delete(item);
        if (then !== (was.get(item) || 0)) diff[item] = then - (was.get(item) || 0);
      }
      return { id: k.id, kind: k.kind, rev: k.rev, items: Object.fromEntries(items), diff };
    });
    return { ...out, at: iso(row.at) };
  }

  const characterOf = (rc) => {
    const ch = q.byId.get(number(rc.params.id));
    if (!ch) throw new HttpError(404, "not_found", "No such character.");
    return ch;
  };

  router.get("/api/presence/arp/admin/characters/:id/past", siteAdmin(async (req, res, rc) => {
    const ch = characterOf(rc);
    rc.json(200, { ok: true, rev: ch.rev, now: { money: ch.money, bank: ch.bank }, then: past(ch, number(rc.query.get("log"))) });
  }));

  router.post("/api/presence/arp/admin/characters/:id/past", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    let then;
    tx(() => {
      const ch = characterOf(rc);
      const t = now();
      if (body.rev !== ch.rev) throw new HttpError(409, "conflict", "Changed since you read it: look again.");
      then = past(ch, number(body.log));
      if (!whole(then.money, s.moneyMax) || !whole(Math.abs(then.bank), s.moneyMax)) throw new HttpError(409, "no_past", "The log does not add up to an amount of money this character can have.");
      const items = {};
      for (const k of then.containers) {
        if (!Object.keys(k.diff).length) continue;
        items[k.id] = k.diff;
        q.itemsClear.run(k.id);
        for (const [item, num] of Object.entries(k.items)) q.itemPut.run(k.id, item, num);
        q.containerBump.run(k.id, k.rev);
      }
      q.put.run(then.money, then.bank, ch.data, t, ch.id, ch.rev);
      q.edited.run(ch.id);
      log(rc.account, "past", { character: ch.id, account: ch.account_id }, { to: then.at, row: number(body.log), money: [ch.money, then.money], bank: [ch.bank, then.bank], items });
    });
    rc.json(200, { ok: true, then });
  }));

  router.post("/api/presence/arp/admin/log/:id/back", siteAdmin(async (req, res, rc) => {
    let out;
    tx(() => {
      const r = get("SELECT * FROM arp_log WHERE id = ?", number(rc.params.id));
      const d = r ? parsed(r.detail || "") : null;
      const kept = d && (r.action === "delete" ? d : r.action === "admin_edit" && d.what === "delete" ? d.before : null);
      if (!kept) throw new HttpError(404, "not_found", "That row is not the deletion of a character.");
      if (!Array.isArray(kept.containers)) throw new HttpError(409, "not_kept", "That deletion did not keep what the character had.");
      if (q.byId.get(r.character_id)) throw new HttpError(409, "there", "That character is there already.");
      if (!accounts.getById(r.account_id)) throw new HttpError(409, "no_account", "Its account does not exist any more.");
      const { slot } = rise({ id: r.character_id, account: r.account_id, name: kept.name, server: r.server, kept: { ...kept, created: kept.created || r.at } }, now());
      log(rc.account, "back", { character: r.character_id, account: r.account_id }, { name: kept.name, slot, row: r.id });
      out = { character: r.character_id, name: kept.name, slot };
    });
    rc.json(200, { ok: true, ...out });
  }));
}
