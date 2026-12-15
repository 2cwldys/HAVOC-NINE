// arpadmin.js -- H9's site admins change the factions and the ships of the central roleplay store (arp.js). The window for it
// is tools\central_debug. The calls that only look, a faction's new name and its end, and the end of a ship's hold are in
// arpfactions.js and arpships.js.
//
//   POST   /api/presence/arp/admin/factions                      { name, leader, bank }   leader: the character's number
//   PUT    /api/presence/arp/admin/factions/:id                  { rev, bank, hidden, ranks: [[was, name, rights, pay]] }
//                                                                was: the rank's place until now, null for a new one
//   PUT    /api/presence/arp/admin/factions/:id/members/:member  { rank }   takes a character in, or changes the rank; 0 makes the leader
//   DELETE /api/presence/arp/admin/factions/:id/members/:member
//   POST   /api/presence/arp/admin/ships                         { kind, name, owner, price, fuel }
//   PUT    /api/presence/arp/admin/ships/:id                     { rev, name, owner, fuel, price, law, crew: [[member, rights]], cargo: [[box, cell, item, num]], stash }
//   POST   /api/presence/arp/admin/ships/:id/call                the server that has it puts it away once nobody is aboard, and lets it go
//   POST   /api/presence/arp/admin/ships/:id/deed                the deeds until now are void; the new one is in the owner's inventory
//   POST   /api/presence/arp/admin/ships/:id/end                 { name }
//
// What is left out of a PUT stays. owner and a member of the crew are c<character>, a<account> or, crew only, fac:<faction>.
//
// Servers. The factions are only here, and a server hears of a change at its next renew; a character that is taken into one
// is loaded again. A ship is in the memory of the server that has it, so it is changed only while none has it: it is called in
// first, or its hold is ended (admin/ships/:id/release), and then what that server had not saved yet is lost.

import { deedName } from "./arpships.js";

const STASHED = 0, RESERVED = 8, GONE = 9, LAW_FITTED = 1, LAW_ON = 2;
const CALL_SECONDS = 900, MAX_CREW = 64, MAX_CELLS = 1024, FUEL = 1000000;
const TEXT = /^[\x20-\x7e]{1,32}$/;
const MEMBER = /^(?:[ac]|fac:)[1-9]\d{0,14}$/;

export function createArpAdmin(c) {
  const { db, router, tx, HttpError, s, q, accounts, now, whole, record, siteAdmin, audit, leasedBy, serverName, factions, ships, ITEM } = c;
  const { view: factionView, title, cleanName, putRanks, Refused, RANKS, MEMBERS, BANK, PAY, ALL } = factions.books;
  const a = {
    faction: db.prepare("SELECT * FROM arp_factions WHERE id = ?"),
    factionAdd: db.prepare("INSERT INTO arp_factions (name, bank, created_at, updated_at) VALUES (?, ?, ?, ?)"),
    factionPut: db.prepare("UPDATE arp_factions SET bank = ?, hidden = ? WHERE id = ?"),
    touch: db.prepare("UPDATE arp_factions SET rev = rev + 1, updated_at = ? WHERE id = ?"),
    ranks: db.prepare("SELECT pos, name, rights, pay FROM arp_faction_ranks WHERE faction_id = ? ORDER BY pos"),
    members: db.prepare("SELECT * FROM arp_faction_members WHERE faction_id = ?"),
    member: db.prepare("SELECT m.*, f.name AS faction FROM arp_faction_members m JOIN arp_factions f ON f.id = m.faction_id WHERE m.character_id = ?"),
    memberAdd: db.prepare("INSERT INTO arp_faction_members (character_id, faction_id, rank, joined_at) VALUES (?, ?, ?, ?)"),
    memberRank: db.prepare("UPDATE arp_faction_members SET rank = ? WHERE character_id = ?"),
    memberDel: db.prepare("DELETE FROM arp_faction_members WHERE character_id = ?"),
    invitesOff: db.prepare("DELETE FROM arp_faction_invites WHERE character_id = ?"),

    ship: db.prepare("SELECT * FROM arp_ships WHERE id = ?"),
    shipAdd: db.prepare(`INSERT INTO arp_ships (kind, name, owner, owner_name, state, fuel, price, created_at, updated_at) VALUES (?, ?, ?, ?, 0, ?, ?, ?, ?)`),
    shipPut: db.prepare(`UPDATE arp_ships SET name = ?, owner = ?, owner_name = ?, fuel = ?, price = ?, law = ? WHERE id = ?`),
    shipStash: db.prepare("UPDATE arp_ships SET state = ?, server = NULL, map = '', bay = 0, due = 0, empty = 0, orbit = NULL WHERE id = ?"),
    // nobody has it, and what a server read before this is out of date
    shipDone: db.prepare("UPDATE arp_ships SET rev = rev + 1, lease_rev = rev + 1, lease_server = NULL, lease_until = NULL, wanted_by = NULL, wanted_until = NULL, updated_at = ? WHERE id = ?"),
    shipDeed: db.prepare("UPDATE arp_ships SET deed = ? WHERE id = ?"),
    want: db.prepare("UPDATE arp_ships SET wanted_by = ?, wanted_until = ? WHERE id = ?"),
    deedAdd: db.prepare("INSERT INTO arp_ship_deeds (ship_id, valid) VALUES (?, 1)"),
    deedVoid: db.prepare("UPDATE arp_ship_deeds SET valid = 0 WHERE ship_id = ? AND num <> ?"),
    crew: db.prepare("SELECT member, name, rights FROM arp_ship_crew WHERE ship_id = ? ORDER BY name, member"),
    crewClear: db.prepare("DELETE FROM arp_ship_crew WHERE ship_id = ?"),
    crewAdd: db.prepare("INSERT INTO arp_ship_crew (ship_id, member, name, rights) VALUES (?, ?, ?, ?)"),
    cargo: db.prepare("SELECT box, cell, item, num FROM arp_ship_cargo WHERE ship_id = ? ORDER BY box, cell"),
    cargoClear: db.prepare("DELETE FROM arp_ship_cargo WHERE ship_id = ?"),
    benchesGone: db.prepare("UPDATE arp_ships SET benches = NULL WHERE id = ?"),
    cargoAdd: db.prepare("INSERT INTO arp_ship_cargo (ship_id, box, cell, item, num) VALUES (?, ?, ?, ?, ?)"),
    guestsGone: db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ?"),
    unclaimed: db.prepare("UPDATE arp_ships SET claim_until = NULL WHERE id = ?"),
    trip: db.prepare("SELECT 1 FROM arp_trips WHERE ship_id = ? AND until >= ?"),
    tripDel: db.prepare("DELETE FROM arp_trips WHERE ship_id = ?"),
  };

  const bad = (message) => new HttpError(400, "bad_request", message);
  const conflict = () => new HttpError(409, "conflict", "Changed since you read it: read it again.");
  const number = (raw) => (/^[1-9]\d{0,14}$/.test(String(raw)) ? Number(raw) : 0);

  function log(admin, what, thing, name, detail) {
    record(null, null, null, "admin_edit", { by: admin.username, what, ...thing, ...detail });
    const [[kind, id]] = Object.entries(thing);
    if (audit) audit.record({ actor: admin, action: "arp." + what.replace(" ", "."), target: null, targetName: name, subject: "central ARP " + kind + " " + id, detail: JSON.stringify(detail) });
  }

  // Runs fn in one step. What a faction refuses is the admin's answer.
  function step(fn) {
    let out;
    try {
      tx(() => { out = fn(now()); });
    } catch (e) {
      if (e instanceof Refused) throw new HttpError(400, e.code, e.message);
      throw e;
    }
    return out;
  }

  // The server that plays this character loads it again
  function reload(ch, t) {
    q.charBump.run(t, ch.id);
    q.edited.run(ch.id);
  }

  // ---- factions -----------------------------------------------------------------------------------------------------

  function factionOf(rc) {
    const f = a.faction.get(number(rc.params.id));
    if (!f) throw new HttpError(404, "not_found", "No such faction.");
    if (f.gone === 1) throw new HttpError(409, "gone", "That faction is no more.");
    return f;
  }

  function characterOf(raw) {
    const ch = q.byId.get(number(raw));
    if (!ch) throw new HttpError(404, "no_character", "No such character.");
    return ch;
  }

  function free(ch, but = 0) {
    const m = a.member.get(ch.id);
    if (m && m.faction_id !== but) throw new HttpError(409, "in_one", ch.name + " is in " + m.faction + " already.");
    return m;
  }

  router.post("/api/presence/arp/admin/factions", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const bank = body.bank === undefined ? 0 : body.bank;
    if (!whole(bank, BANK)) throw bad("bank: a whole number from 0 to " + BANK + ".");
    const id = step((t) => {
      const ch = characterOf(body.leader);
      free(ch);
      const name = title(body.name);
      const f = Number(a.factionAdd.run(name, bank, t, t).lastInsertRowid);
      putRanks(f, factions.books.FIRST);
      a.memberAdd.run(ch.id, f, 0, t);
      a.invitesOff.run(ch.id);
      reload(ch, t);
      log(rc.account, "faction new", { faction: f }, name, { name, leader: "c" + ch.id, bank });
      return f;
    });
    rc.json(200, { ok: true, faction: factionView(a.faction.get(id)) });
  }));

  router.put("/api/presence/arp/admin/factions/:id", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const f = step((t) => {
      const cur = factionOf(rc);
      if (body.rev !== cur.rev) throw conflict();
      const bank = body.bank === undefined ? cur.bank : body.bank;
      const hidden = body.hidden === undefined ? cur.hidden : body.hidden;
      if (!whole(bank, BANK)) throw bad("bank: a whole number from 0 to " + BANK + ".");
      if (!whole(hidden, 1)) throw bad("hidden: 0 or 1.");
      const changed = {};
      if (bank !== cur.bank) changed.bank = [cur.bank, bank];
      if (hidden !== cur.hidden) changed.hidden = [cur.hidden, hidden];
      if (body.ranks !== undefined) {
        const old = a.ranks.all(cur.id);
        const list = body.ranks;
        if (!Array.isArray(list) || list.length < 2 || list.length > RANKS) throw bad("ranks: 2 to " + RANKS + ".");
        const place = new Map(); // the rank until now -> the rank from now on
        const ranks = list.map((r, i) => {
          if (!Array.isArray(r) || !(r[0] === null || (whole(r[0], old.length - 1) && !place.has(r[0]))) || !whole(r[2], ALL) || !whole(r[3], PAY)) throw bad("ranks: [was, name, rights 0 to " + ALL + ", pay 0 to " + PAY + "].");
          if (r[0] !== null) place.set(r[0], i);
          return { name: cleanName(r[1], 2, 20), rights: i === 0 ? ALL : r[2], pay: r[3] };
        });
        if (place.get(0) !== 0) throw bad("ranks: the leader's stays the first.");
        // who had a rank that is gone gets the one that stands in its place, or the lowest
        for (const m of a.members.all(cur.id)) a.memberRank.run(place.has(m.rank) ? place.get(m.rank) : Math.min(m.rank, ranks.length - 1), m.character_id);
        putRanks(cur.id, ranks);
        changed.ranks = [old.map((r) => [r.name, r.rights, r.pay]), ranks.map((r) => [r.name, r.rights, r.pay])];
      }
      a.factionPut.run(bank, hidden, cur.id);
      a.touch.run(t, cur.id);
      log(rc.account, "faction edit", { faction: cur.id }, cur.name, changed);
      return cur.id;
    });
    rc.json(200, { ok: true, faction: factionView(a.faction.get(f)) });
  }));

  router.put("/api/presence/arp/admin/factions/:id/members/:member", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const f = step((t) => {
      const cur = factionOf(rc);
      const ch = characterOf(rc.params.member);
      const m = free(ch, cur.id);
      const ranks = a.ranks.all(cur.id);
      if (!whole(body.rank, ranks.length - 1)) throw bad("rank: 0 to " + (ranks.length - 1) + ".");
      const all = a.members.all(cur.id);
      if (!m && all.length >= MEMBERS) throw new HttpError(409, "full", "A faction has at most " + MEMBERS + " members.");
      if (m && m.rank === 0 && body.rank !== 0) throw new HttpError(409, "leader", ch.name + " leads it: make somebody else leader first.");
      if (body.rank === 0) for (const x of all) if (x.rank === 0 && x.character_id !== ch.id) a.memberRank.run(1, x.character_id);
      if (m) a.memberRank.run(body.rank, ch.id);
      else {
        a.memberAdd.run(ch.id, cur.id, body.rank, t);
        a.invitesOff.run(ch.id);
        reload(ch, t); // its server does not know this faction yet
      }
      a.touch.run(t, cur.id);
      log(rc.account, "faction member", { faction: cur.id }, cur.name, { member: "c" + ch.id, name: ch.name, rank: [m ? m.rank : null, body.rank] });
      return cur.id;
    });
    rc.json(200, { ok: true, faction: factionView(a.faction.get(f)) });
  }));

  router.delete("/api/presence/arp/admin/factions/:id/members/:member", siteAdmin(async (req, res, rc) => {
    const f = step((t) => {
      const cur = factionOf(rc);
      const ch = characterOf(rc.params.member);
      const m = a.member.get(ch.id);
      if (!m || m.faction_id !== cur.id) throw new HttpError(404, "no_member", ch.name + " is not in that faction.");
      if (m.rank === 0) throw new HttpError(409, "leader", ch.name + " leads it: make somebody else leader first, or end the faction.");
      a.memberDel.run(ch.id);
      a.touch.run(t, cur.id);
      log(rc.account, "faction member", { faction: cur.id }, cur.name, { member: "c" + ch.id, name: ch.name, rank: [m.rank, null] });
      return cur.id;
    });
    rc.json(200, { ok: true, faction: factionView(a.faction.get(f)) });
  }));

  // ---- ships --------------------------------------------------------------------------------------------------------

  function shipOf(rc) {
    const sh = a.ship.get(number(rc.params.id));
    if (!sh || sh.state === RESERVED) throw new HttpError(404, "not_found", "No such ship.");
    if (sh.state === GONE) throw new HttpError(409, "gone", "That ship is no more.");
    return sh;
  }

  // The ship, when no server has it and it is not on its way
  function still(rc, t) {
    const sh = shipOf(rc);
    const holder = leasedBy(sh, t);
    if (holder) throw new HttpError(409, "held", sh.name + " is on " + serverName(holder) + ": call it in first, or end the hold.", { body: { server: holder, seconds: sh.lease_until - t } });
    if (a.trip.get(sh.id, t)) throw new HttpError(409, "flying", sh.name + " is on its way with people aboard: wait until it is there.");
    return sh;
  }

  // Somebody as a ship names them, and that name
  function person(member, crew) {
    if (member === "" && !crew) return "";
    if (typeof member !== "string" || !MEMBER.test(member) || (!crew && member.startsWith("fac:"))) throw bad(crew ? "crew: c<character>, a<account> or fac:<faction>." : "owner: c<character>, a<account> or empty.");
    const id = Number(member.replace(/^\D+/, ""));
    const x = member[0] === "c" ? q.byId.get(id) : member[0] === "a" ? accounts.getById(id) : a.faction.get(id);
    if (!x || x.gone === 1) throw new HttpError(404, "not_found", "Nobody is " + member + ".");
    return String(x.name || x.username).slice(0, 32);
  }

  // A new deed. The ones until now are void. It goes into the inventory of the character that owns the ship.
  function deed(sh, t) {
    const num = Number(a.deedAdd.run(sh.id).lastInsertRowid);
    a.deedVoid.run(sh.id, num);
    a.shipDeed.run(num, sh.id);
    const ch = sh.owner[0] === "c" ? q.byId.get(Number(sh.owner.slice(1))) : null;
    const k = ch ? q.containersOf.all(ch.id).find((x) => x.kind === "inventory") : null;
    if (k) {
      q.itemPut.run(k.id, deedName(num), 1);
      q.containerBump.run(k.id, k.rev);
      reload(ch, t);
    }
    return { deed: deedName(num), given: k ? ch.name : null };
  }

  const answer = (rc, id, more = {}) => rc.json(200, { ok: true, ...more, ship: ships.view(a.ship.get(id), now()) });

  function name(v) {
    if (typeof v !== "string" || !TEXT.test(v) || v.trim() !== v) throw bad("name: 1 to 32 printable ASCII characters.");
    return v;
  }

  router.post("/api/presence/arp/admin/ships", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const kind = name(body.kind);
    const called = name(body.name);
    const fuel = body.fuel === undefined ? 0 : body.fuel;
    const price = body.price === undefined ? 0 : body.price;
    if (!whole(fuel, FUEL)) throw bad("fuel: 0 to " + FUEL + ".");
    if (!whole(price, s.moneyMax)) throw bad("price: 0 to " + s.moneyMax + ".");
    const r = step((t) => {
      const owner = body.owner === undefined ? "" : body.owner;
      const ownerName = person(owner, false);
      const id = Number(a.shipAdd.run(kind, called, owner, ownerName, fuel, price, t, t).lastInsertRowid);
      const d = deed(a.ship.get(id), t);
      log(rc.account, "ship new", { ship: id }, called, { kind, name: called, owner, fuel, price, deed: d.deed });
      return { id, d };
    });
    answer(rc, r.id, r.d);
  }));

  router.put("/api/presence/arp/admin/ships/:id", siteAdmin(async (req, res, rc) => {
    const body = await rc.body({ maxBytes: 262144 });
    const id = step((t) => {
      const sh = still(rc, t);
      if (body.rev !== sh.rev) throw conflict();
      const v = {
        name: body.name === undefined ? sh.name : name(body.name),
        owner: body.owner === undefined ? sh.owner : body.owner,
        fuel: body.fuel === undefined ? sh.fuel : body.fuel,
        price: body.price === undefined ? sh.price : body.price,
        law: body.law === undefined ? sh.law : body.law,
      };
      if (!whole(v.fuel, FUEL)) throw bad("fuel: 0 to " + FUEL + ".");
      if (!whole(v.price, s.moneyMax)) throw bad("price: 0 to " + s.moneyMax + ".");
      if (!whole(v.law, 7)) throw bad("law: 1 a transponder, 2 it is on, 4 impounded, added up.");
      if (!(v.law & LAW_FITTED)) v.law &= ~LAW_ON;
      const ownerName = v.owner === sh.owner ? sh.owner_name : person(v.owner, false);
      const changed = {};
      for (const k of Object.keys(v)) if (v[k] !== sh[k]) changed[k] = [sh[k], v[k]];
      if (v.owner !== sh.owner) {
        a.guestsGone.run(sh.id); // a new owner has guests of his own (arpspace.js)
        a.unclaimed.run(sh.id);
      }

      if (body.crew !== undefined) {
        if (!Array.isArray(body.crew) || body.crew.length > MAX_CREW) throw bad("crew: at most " + MAX_CREW + ".");
        const was = new Map(a.crew.all(sh.id).map((w) => [w.member, w]));
        const crew = new Map();
        for (const w of body.crew) {
          if (!Array.isArray(w) || !whole(w[1], 127)) throw bad("crew: [member, rights 0 to 127].");
          crew.set(w[0], [was.has(w[0]) ? was.get(w[0]).name : person(w[0], true), w[1]]);
        }
        changed.crew = [[...was.values()].map((w) => w.member + ":" + w.rights).join(" "), [...crew].map(([m, w]) => m + ":" + w[1]).join(" ")];
        if (changed.crew[0] === changed.crew[1]) delete changed.crew;
        a.crewClear.run(sh.id);
        for (const [m, w] of crew) a.crewAdd.run(sh.id, m, w[0], w[1]);
      }

      if (body.cargo !== undefined) {
        if (!Array.isArray(body.cargo) || body.cargo.length > MAX_CELLS) throw bad("cargo: at most " + MAX_CELLS + " cells.");
        const cells = new Map();
        for (const k of body.cargo) {
          if (!Array.isArray(k) || !whole(k[0], 99) || !whole(k[1], 9999) || typeof k[2] !== "string" || !ITEM.test(k[2]) || !whole(k[3], s.itemMax) || !k[3]) throw bad("cargo: [box, cell, item, count].");
          if (cells.has(k[0] + " " + k[1])) throw bad("cargo: one item in a cell.");
          cells.set(k[0] + " " + k[1], k);
        }
        const diff = {};
        for (const k of a.cargo.all(sh.id)) diff[k.item] = (diff[k.item] || 0) - k.num;
        for (const k of cells.values()) diff[k[2]] = (diff[k[2]] || 0) + k[3];
        for (const k of Object.keys(diff)) if (!diff[k]) delete diff[k];
        if (Object.keys(diff).length) changed.items = diff;
        a.cargoClear.run(sh.id);
        for (const k of cells.values()) a.cargoAdd.run(sh.id, ...k);
      }

      a.shipPut.run(v.name, v.owner, ownerName, v.fuel, v.price, v.law, sh.id);
      if (body.stash === true && sh.state !== STASHED) {
        changed.state = [sh.state, STASHED];
        a.shipStash.run(STASHED, sh.id);
        a.tripDel.run(sh.id);
      }
      a.shipDone.run(t, sh.id);
      log(rc.account, "ship edit", { ship: sh.id }, v.name, changed);
      return sh.id;
    });
    ships.left(id);
    answer(rc, id);
  }));

  router.post("/api/presence/arp/admin/ships/:id/call", siteAdmin(async (req, res, rc) => {
    const r = step((t) => {
      const sh = shipOf(rc);
      const holder = leasedBy(sh, t);
      if (!holder) return { id: sh.id, called: false };
      a.want.run("HAVOC 9 staff", t + CALL_SECONDS, sh.id);
      log(rc.account, "ship call", { ship: sh.id }, sh.name, { server: holder });
      return { id: sh.id, called: true };
    });
    answer(rc, r.id, { called: r.called });
  }));

  router.post("/api/presence/arp/admin/ships/:id/deed", siteAdmin(async (req, res, rc) => {
    const r = step((t) => {
      const sh = still(rc, t);
      const d = deed(sh, t);
      a.shipDone.run(t, sh.id);
      log(rc.account, "ship deed", { ship: sh.id }, sh.name, { before: sh.deed ? deedName(sh.deed) : null, after: d.deed, given: d.given });
      return { id: sh.id, d };
    });
    ships.left(r.id);
    answer(rc, r.id, r.d);
  }));

  router.post("/api/presence/arp/admin/ships/:id/end", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const id = step((t) => {
      const sh = still(rc, t);
      if (String(body.name || "") !== sh.name) throw new HttpError(400, "confirm", "Type the ship's name to remove it.");
      log(rc.account, "ship end", { ship: sh.id }, sh.name, { kind: sh.kind, owner: sh.owner, fuel: sh.fuel, crew: a.crew.all(sh.id).map((w) => w.member + ":" + w.rights), cargo: a.cargo.all(sh.id).map((k) => [k.box, k.cell, k.item, k.num]) });
      a.deedVoid.run(sh.id, 0);
      a.crewClear.run(sh.id);
      a.cargoClear.run(sh.id);
      a.benchesGone.run(sh.id);
      a.guestsGone.run(sh.id);
      a.tripDel.run(sh.id);
      a.shipStash.run(GONE, sh.id);
      a.shipDone.run(t, sh.id);
      return sh.id;
    });
    ships.left(id);
    rc.json(200, { ok: true });
  }));

  return { deed, shipDone: (id, t) => a.shipDone.run(t, id), shipStash: (id) => { a.shipStash.run(STASHED, id); a.tripDel.run(id); }, factionTouch: (id, t) => a.touch.run(t, id) }; // arpcheck.js
}
