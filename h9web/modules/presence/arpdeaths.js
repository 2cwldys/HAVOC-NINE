// arpdeaths.js -- permanent death in HAVOC 9's central roleplay store (arp.js). docs\ARP_CENTRAL.txt is the guide.
//
// The setting ck (arpsettings.js), off by default. While it is on, a character that dies on a central server, for any
// reason and on any map, is deleted. The claim and every renew tell a server whether it is on ("ck"). The server sends the
// dead character's last save in a commit (arpships.js) with dead: "c<character>": the save is written as any other, so what
// fell into the body is no longer on the character, and then, in the same step, the character is buried. Its part of the
// answer says dead: true. While ck is off, dead changes nothing. Nor does it for a central admin (arp.js: arp_admins, and H9's
// site admins): their characters do not die for good.
//
// What becomes of it:
//   the character   a row in arp_graves with everything it still had. H9's site admins can bring it back.
//   its ships       claim_until: for ckClaimHours any crew member may take the ship over. The owner's name stays on it until
//                   then. A server does that as any other change of owner, with a new deed, and that ends the time. So does
//                   whoever has the old deed and puts his name on it first. Nobody did: the ship is removed with all that
//                   is in it. A server that holds the ship does that itself, because people may be aboard; every renew
//                   tells it the time left ("claims": [[ship, seconds, owner]], 0 for a time that has run out). A ship nobody
//                   holds is removed here.
//   other crews     it is off the crew of every ship, and what was owed to it goes (arpships.js gone). A server that has one of
//                   the ships hears it in its renews ("off"), and a save that still names it is written without it. Both are kept
//                   in the grave: a restore puts them back, on the ships no server has (arpships.js back).
//   its faction     goes to whoever stands highest, and ends without members (arpfactions.js, heirs)
//   its name        nobody may give to a new character, on any account (arp_dead_names; letter case and spaces do not matter),
//                   until a site admin releases it, resets the list or brings the character back. A server with
//                   h9_ck_reusename 1 says reuse: true in arp/create, and mayReuse decides whether that counts there.
//   its homes       are in each server's own database. A server asks which of the owners it knows are dead:
//
//   POST /api/presence/arp/graves                     { members: ["c12"] } -> { dead: ["c12"] }
// and for H9's site admins on the site:
//   GET  /api/presence/arp/admin/graves?q=<text>      the dead, the latest first, by name or account
//   POST /api/presence/arp/admin/graves/:id/restore   bring one back, with the ships nobody has claimed
//   GET  /api/presence/arp/admin/dead-names?q=<text>  the names nobody may take, the latest first
//   POST /api/presence/arp/admin/dead-names/release   { name }: anybody may take it again
//   POST /api/presence/arp/admin/dead-names/reset     { confirm: "RESET" }: all of them

import { SLOT_LIMIT } from "./arpsettings.js";

const MEMBER = /^c[1-9]\d{0,14}$/;
const MOST = 500;
const nameKey = (name) => name.trim().replace(/\s+/g, " ").toLowerCase();

export function createArpDeaths(c) {
  const { db, router, tx, HttpError, s, q, now, iso, record, siteAdmin, audit, serverCall, serverName, factions, spared, ships, mayReuse } = c;
  const d = {
    add: db.prepare("INSERT INTO arp_graves (character_id, account_id, name, server, at, kept) VALUES (?, ?, ?, ?, ?, ?)"),
    dead: db.prepare("SELECT 1 FROM arp_graves WHERE character_id = ? AND restored_at IS NULL"),
    byId: db.prepare("SELECT * FROM arp_graves WHERE id = ?"),
    find: db.prepare(`SELECT g.*, a.username FROM arp_graves g JOIN accounts a ON a.id = g.account_id
      WHERE a.username LIKE ? ESCAPE '\\' OR g.name LIKE ? ESCAPE '\\' ORDER BY g.id DESC LIMIT 200`),
    restored: db.prepare("UPDATE arp_graves SET restored_at = ? WHERE id = ?"),
    back: db.prepare("INSERT INTO arp_characters (id, account_id, slot, name, money, bank, data, last_server, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"),
    ships: db.prepare("SELECT id, name FROM arp_ships WHERE state < 8 AND owner = ?"),
    claimable: db.prepare("UPDATE arp_ships SET claim_until = ? WHERE state < 8 AND owner = ?"),
    claims: db.prepare("SELECT id, claim_until, owner FROM arp_ships WHERE state < 8 AND lease_server = ? AND claim_until IS NOT NULL ORDER BY id"),
    over: db.prepare(`SELECT * FROM arp_ships WHERE state < 8 AND claim_until <= ? AND (lease_server IS NULL OR lease_until < ?)
      AND id NOT IN (SELECT ship_id FROM arp_trips WHERE until >= ?)`),
    gone: db.prepare(`UPDATE arp_ships SET state = 9, server = NULL, claim_until = NULL, guns = '', benches = NULL, lease_server = NULL, lease_until = NULL, wanted_by = NULL, wanted_until = NULL,
      rev = rev + 1, updated_at = ? WHERE id = ?`),
    deedVoid: db.prepare("UPDATE arp_ship_deeds SET valid = 0 WHERE ship_id = ?"),
    crew: db.prepare("DELETE FROM arp_ship_crew WHERE ship_id = ?"),
    cargo: db.prepare("DELETE FROM arp_ship_cargo WHERE ship_id = ?"),
    cargoNum: db.prepare("SELECT COALESCE(SUM(num), 0) AS n FROM arp_ship_cargo WHERE ship_id = ?"),
    guests: db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ?"),
    nameAdd: db.prepare("INSERT OR REPLACE INTO arp_dead_names (key, name, grave_id, account_id, at) VALUES (?, ?, ?, ?, ?)"),
    nameGet: db.prepare("SELECT * FROM arp_dead_names WHERE key = ?"),
    nameBack: db.prepare("DELETE FROM arp_dead_names WHERE grave_id = ?"),
    nameDel: db.prepare("DELETE FROM arp_dead_names WHERE key = ?"),
    nameNum: db.prepare("SELECT count(*) AS n FROM arp_dead_names"),
    nameFind: db.prepare(`SELECT n.*, a.username FROM arp_dead_names n LEFT JOIN accounts a ON a.id = n.account_id
      WHERE n.name LIKE ? ESCAPE '\\' OR a.username LIKE ? ESCAPE '\\' ORDER BY n.at DESC, n.key LIMIT 200`),
    nameReset: db.prepare("DELETE FROM arp_dead_names"),
  };

  // Inside the commit's transaction, after the character's last save. What its faction needs is done by heirs() after it.
  function bury(account, id, server, t) {
    const ch = q.byId.get(id);
    const off = ships.gone(account, ch, server, t); // off every crew, everywhere, and what was owed to it
    const kept = { slot: ch.slot, money: ch.money, bank: ch.bank, data: ch.data, created: ch.created_at,
      containers: q.containersOf.all(id).map((k) => ({ kind: k.kind, label: k.label, items: Object.fromEntries(q.items.all(k.id).map((r) => [r.item, r.num])) })),
      crew: off.crew, owed: off.owed };
    const owned = d.ships.all("c" + id);
    const grave = Number(d.add.run(id, ch.account_id, ch.name, server, t, JSON.stringify(kept)).lastInsertRowid);
    d.nameAdd.run(nameKey(ch.name), ch.name, grave, ch.account_id, t);
    d.claimable.run(t + s.ckClaimHours * 3600, "c" + id);
    record(account, ch, server, "death", { slot: ch.slot, name: ch.name, money: ch.money, bank: ch.bank, ...(owned.length ? { ships: owned.map((x) => x.id) } : {}), ...(off.crew.length ? { crew: off.crew.map((x) => x[0]) } : {}) });
    q.remove.run(id);
  }

  // A new character's name: not one of the dead, unless the server lets names be used again and may
  function named(name, server, reuse) {
    if ((reuse === true && mayReuse(server)) || !d.nameGet.get(nameKey(name))) return;
    throw new HttpError(409, "dead_name", "A character of that name has died for good, and nobody can take the name again. Choose another one.");
  }

  // Whether this save is the last one of a character that has died for good
  function died(ch, b) {
    if (b.dead === undefined || b.dead === null) return false;
    if (b.dead !== "c" + ch.id) throw new HttpError(409, "conflict", "dead: another character is in that slot now.");
    return s.ck === 1 && !spared(ch);
  }

  const renew = (server, t) => ({ ck: s.ck, claims: d.claims.all(server).map((r) => [r.id, Math.max(0, r.claim_until - t), r.owner]) });

  function sweep(t) {
    tx(() => {
      for (const sh of d.over.all(t, t, t)) {
        const items = d.cargoNum.get(sh.id).n;
        d.gone.run(t, sh.id);
        d.deedVoid.run(sh.id);
        d.crew.run(sh.id);
        d.cargo.run(sh.id);
        d.guests.run(sh.id);
        record(null, null, null, "ship_unclaimed", { ship: sh.id, name: sh.name, owner: sh.owner, ownerName: sh.owner_name, items });
      }
    });
  }

  router.post("/api/presence/arp/graves", async (req, res, rc) => {
    const { body } = await serverCall(req, rc, { write: false, player: false });
    if (!Array.isArray(body.members) || body.members.length > MOST || !body.members.every((m) => MEMBER.test(String(m)))) throw new HttpError(400, "bad_request", "members: at most " + MOST + ", each c<character>.");
    rc.json(200, { ok: true, dead: body.members.filter((m) => d.dead.get(Number(m.slice(1)))) });
  }, { csrf: false });

  // ---- H9's site admins ---------------------------------------------------------------------------------------------

  function view(g) {
    const kept = JSON.parse(g.kept);
    return { id: g.id, character: g.character_id, name: g.name, account: g.username, server: g.server, serverName: g.server ? serverName(g.server) : null, at: iso(g.at), restored: g.restored_at ? iso(g.restored_at) : null,
      slot: kept.slot, money: kept.money, bank: kept.bank, items: kept.containers.reduce((n, k) => n + Object.values(k.items).reduce((a, b) => a + b, 0), 0) };
  }

  router.get("/api/presence/arp/admin/graves", siteAdmin(async (req, res, rc) => {
    const like = "%" + String(rc.query.get("q") || "").trim().slice(0, 64).replace(/[\\%_]/g, (x) => "\\" + x) + "%";
    rc.json(200, { ok: true, graves: d.find.all(like, like).map(view) });
  }));

  // A character that was deleted, there again with what was kept of it; in its slot if that is free, with its places in crews (arpships.js back).
  // { slot, missed: the ships a server holds, whose owner takes him on again }
  function rise({ id, account, name, server, kept }, t) {
    const free = (n) => !q.bySlot.get(account, n);
    const slot = free(kept.slot) ? kept.slot : Array.from({ length: SLOT_LIMIT }, (_, i) => i + 1).find(free);
    if (!slot) throw new HttpError(409, "no_slot", "The account has a character in every slot.");
    d.back.run(id, account, slot, name, kept.money, kept.bank, kept.data, server, kept.created, t);
    for (const k of kept.containers) {
      const r = q.containerAdd.run(k.kind, id, k.label || "", t);
      for (const [item, num] of Object.entries(k.items)) q.itemPut.run(Number(r.lastInsertRowid), item, num);
    }
    return { slot, missed: ships.back(id, kept, t) };
  }

  router.post("/api/presence/arp/admin/graves/:id/restore", siteAdmin(async (req, res, rc) => {
    const t = now();
    let slot;
    let missed;
    let g;
    tx(() => {
      g = /^\d{1,15}$/.test(String(rc.params.id)) ? d.byId.get(Number(rc.params.id)) : null;
      if (!g) throw new HttpError(404, "not_found", "No such grave.");
      if (g.restored_at) throw new HttpError(409, "restored", "That character is back already.");
      ({ slot, missed } = rise({ id: g.character_id, account: g.account_id, name: g.name, server: g.server, kept: JSON.parse(g.kept) }, t));
      d.claimable.run(null, "c" + g.character_id);
      d.restored.run(t, g.id);
      d.nameBack.run(g.id);
      record({ id: g.account_id }, { id: g.character_id }, null, "admin_edit", { by: rc.account.username, what: "restore", name: g.name, slot, ...(missed.length ? { missed } : {}) });
    });
    if (audit) audit.record({ actor: rc.account, action: "arp.character.restore", target: null, targetName: g.name, subject: "central ARP character " + g.character_id, detail: "slot " + slot });
    rc.json(200, { ok: true, character: g.character_id, slot, ...(missed.length ? { notCrew: missed } : {}) });
  }));

  // ---- the names nobody may take ----------------------------------------------------------------------------------------

  router.get("/api/presence/arp/admin/dead-names", siteAdmin(async (req, res, rc) => {
    const like = "%" + String(rc.query.get("q") || "").trim().slice(0, 64).replace(/[\\%_]/g, (x) => "\\" + x) + "%";
    rc.json(200, { ok: true, total: d.nameNum.get().n, names: d.nameFind.all(like, like).map((n) => ({ name: n.name, account: n.username || null, at: iso(n.at) })) });
  }));

  router.post("/api/presence/arp/admin/dead-names/release", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const n = d.nameGet.get(nameKey(String(body.name || "")));
    if (!n) throw new HttpError(404, "not_found", "That name is not on the list.");
    d.nameDel.run(n.key);
    if (audit) audit.record({ actor: rc.account, action: "arp.deadname.release", target: null, targetName: n.name, subject: "central ARP", detail: "the name can be taken again" });
    rc.json(200, { ok: true, name: n.name });
  }));

  router.post("/api/presence/arp/admin/dead-names/reset", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    if (body.confirm !== "RESET") throw new HttpError(400, "confirm", "confirm: RESET");
    const n = Number(d.nameReset.run().changes);
    if (audit) audit.record({ actor: rc.account, action: "arp.deadname.reset", target: null, targetName: null, subject: "central ARP", detail: n + " names can be taken again" });
    rc.json(200, { ok: true, released: n });
  }));

  return { named, bury, died, renew, sweep, rise, heirs: () => factions.heirs() };
}
