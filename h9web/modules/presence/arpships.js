// arpships.js -- the ships of HAVOC 9's central roleplay store (arp.js), the same on every server, and the commit: several
// characters and ships saved in one step. docs\ARP_CENTRAL.txt is the guide.
//
//   POST /api/presence/arp/commit         { seq, saves: [{ id, slot, ...a save's fields, release, clean, seen, op, dead }], ships: [ship] }
//                                                             clean: with release, how the player left (arp.js, the lease)
//                                                             hold: without it, from the host of a local game: false while he may close it safely
//                                                             seen and op: a change to a faction (arpfactions.js)
//                                                             dead: the character has died for good (arpdeaths.js)
//   POST /api/presence/arp/ships/here     { start }             the ships docked at this server, and those it holds: held from now on.
//                                                             start: a map begins, and what it reads here is all it knows of them
//                                                             trips: who is on the way here aboard one of them (arptravel.js)
//   POST /api/presence/arp/ships/numbers  {}                    numbers for this server's next ships and deeds
//   POST /api/presence/arp/ships/list     { id, slot }          the ships of a character in play here
//   POST /api/presence/arp/ships/claim    { id, slot, ship, ask }   hold one of them; ask: when another server has it, ask
//                                                             that one for it ("stashed": only while it is stashed there)
//   POST /api/presence/arp/ships/find     { id, text }          an account by its name, to make crew or the new owner
//   POST /api/presence/arp/ships/crewoff  { id, slot, ship, member }   take somebody off the crew of a ship this server does not have
// and for H9's site admins on the site:
//   GET  /api/presence/arp/admin/ships?q=<text>     ships by name, kind or owner
//   GET  /api/presence/arp/admin/ships/:id          one ship: crew, cargo, deeds
//   POST /api/presence/arp/admin/ships/:id/release  end the hold, whichever server has it
//
// A ship as the calls write it:
//   { id, rev, kind, name, owner, ownerName, deed, state, map, bay, fuel, due, price, empty, guns,
//     crew: [[member, name, rights]], cargo: [[box, cell, item, num]], benches, release, note, credit }   note: who did what, for the log
//   benches: [[slot, kind, owner, name, x, y, z, yaw]], the crafting benches set down aboard (ARP_H9Craft), each where it stands from the ship's origin;
//   owner c<character> or empty. A bench is its item set down: it counts as one item, so setting one down and packing it up nets to nothing.
//   Without benches a commit leaves them as they are (an older plugin).
// and as they answer it: that, with server and serverName (where it is docked) and held (the server that has it now, or
// null). claim: the seconds its crew can still claim it, its owner being dead for
// good, 0 when they are over, null otherwise (arpdeaths.js). ships/here adds kept: this server had it already, so what it has in memory is newer. owner and member are c<character>, a<account> (a person named while away), or empty for nobody;
// a member can also be fac:<number>, a faction: everybody in it whose rank may use its ships. credit, on a ship
// that is scuttled: money for its owner, at most its price, paid into the bank account when the owner is loaded next.
//
// The commit. A game server keeps its players and ships in memory and writes them behind. An item that goes from a player
// into a hold changes both: written one after the other, a server that dies in between would double or lose it. So
// everything that changed together is one commit: every part is checked, all of them are counted together against the
// server's caps (what only changes hands nets to nothing), and all are written, or none is. release on a part ends this
// server's hold of it with the write.
//
// The order. A player may leave while the answer to the last commit is still on its way, so a commit does not wait for the
// one before it: each names the revs the server knows and a seq that only grows. A part is taken when its rev is not older
// than the server's last claim or an admin's edit (lease_rev): since then only this server has written it. A part that a
// commit with a higher seq has written already was overtaken on its way: what is there is newer, so it is left out
// (skipped in the answer) and the others are written.
//
// What is refused. A character that cannot be written (an admin's edit, a lease that ran out) has its error in its place
// in the answer, and the others are written: the server loads that one again. A ship the server does not have any more
// refuses the whole commit: somebody may have what was in it, so the server loads everybody in the commit again.
//
// The hold. One server has a ship at a time, as a character's lease: the one it is docked at, or the one whose player
// uses it. One that ran out still writes until another server takes the ship. A server takes a ship only through a player in
// play there whom the ship concerns (owner, crew, or the valid deed on him), or because the ship is docked at it. Every renew keeps the holds. A server that stops lets them run out;
// the ship then still stands where it was, and either that server comes back and has it again (ships/here), or its owner
// recalls it from another one. A ship another live server has can be asked for: that server's next renews name it in
// "wanted" with who asked, and it stashes the ship when its crew is not using it and lets it go. Only who may stash a docked ship can
// have it asked for; a stashed one, anybody it concerns.
//
// Off the crew. The owner, or who may change the crew, can take somebody off while another server has the ship. The site does
// it at once. The server that has the ship still has the old list: its renews name the member in "off" until a commit comes
// without him, and until then a commit that still has him is written without him (arp_ship_off; a row ends when the ship goes to
// another server). A ship in open space is in the game of one of its crew, on that player's PC: when none of his characters may
// board it any more, the ship is taken out of that game, as it was last saved.
//
// Deeds. A deed is an item ("Ship Deed H9-0012"), and whoever has it can transfer the ship. A server cannot invent one: a
// save that puts a deed where it was not before is believed only when the deed was in this server's game already
// (custody), and a void deed is never taken back in. Such an item is left out of the save and logged, and the rest of
// the save is written.
//
// Numbers. A ship's and a deed's number are central, and a game server must have them the moment a ship is bought. Each
// server has a few reserved; one that is not used is offered again.

const SPACE = "h9_tsrp_space"; // arpspace.js
const DEED = /^Ship Deed H9-(\d{4,9})$/;
const MEMBER = /^[ac][1-9]\d{0,14}$/;
const CREW = /^(?:[ac]|fac:)[1-9]\d{0,14}$/;
const TEXT = /^[\x20-\x7e]*$/;
const RIGHT_BOARD = 1, RIGHT_STASH = 8, RIGHT_LAUNCH = 16, RIGHT_CREW = 64; // ApolloRP_H9Ships.inc
const STASHED = 0, DOCKED = 1, RECALLED = 2, RESERVED = 8, GONE = 9;
const LAW_FITTED = 1, LAW_ON = 2, LAW_HELD = 4; // ApolloRP_H9ShipStore.inc
const MAX_SAVES = 48, MAX_SHIPS = 16, MAX_CREW = 64, MAX_CELLS = 1024, NUMBERS = 8, WANTED_SECONDS = 180;
const MAX_BENCHES = 15, FAR = 65536, BENCH_KIND = /^[a-z0-9_]{1,15}$/; // arpbenches.js

export const deedName = (num) => "Ship Deed H9-" + String(num).padStart(4, "0");

export function createArpShips(c) {
  const { factions, db, router, tx, HttpError, s, accounts, now, whole, iso, serverName, serverCall, playerAccount, slotOf, characterOrThrow, leasedBy, mustHold, prepare, overCap, record, siteAdmin, forget, ITEM, audit, listenOwner } = c;
  const q = {
    byId: db.prepare("SELECT * FROM arp_ships WHERE id = ?"),
    crew: db.prepare("SELECT member, name, rights FROM arp_ship_crew WHERE ship_id = ? ORDER BY name, member"),
    cargo: db.prepare("SELECT box, cell, item, num FROM arp_ship_cargo WHERE ship_id = ? ORDER BY box, cell"),
    crewClear: db.prepare("DELETE FROM arp_ship_crew WHERE ship_id = ?"),
    crewDel: db.prepare("DELETE FROM arp_ship_crew WHERE ship_id = ? AND member = ?"),
    offPut: db.prepare("INSERT OR REPLACE INTO arp_ship_off (ship_id, member, server, at) VALUES (?, ?, ?, ?)"),
    offOf: db.prepare("SELECT member FROM arp_ship_off WHERE ship_id = ? AND server = ?"),
    offDel: db.prepare("DELETE FROM arp_ship_off WHERE ship_id = ? AND member = ?"),
    offClear: db.prepare("DELETE FROM arp_ship_off WHERE ship_id = ?"),
    offHere: db.prepare("SELECT ship_id, member FROM arp_ship_off WHERE server = ? ORDER BY ship_id, member"),
    crewTouch: db.prepare("UPDATE arp_ships SET rev = rev + 1, updated_at = ? WHERE id = ?"),
    outOf: db.prepare(`UPDATE arp_ships SET server = NULL, lease_server = NULL, lease_until = NULL, rev = rev + 1, lease_rev = rev + 1, wanted_by = NULL, wanted_until = NULL,
      updated_at = ? WHERE id = ?`),
    charactersOf: db.prepare("SELECT * FROM arp_characters WHERE account_id = ?"),
    crewAdd: db.prepare("INSERT INTO arp_ship_crew (ship_id, member, name, rights) VALUES (?, ?, ?, ?)"),
    cargoClear: db.prepare("DELETE FROM arp_ship_cargo WHERE ship_id = ?"),
    cargoAdd: db.prepare("INSERT INTO arp_ship_cargo (ship_id, box, cell, item, num) VALUES (?, ?, ?, ?, ?)"),
    ofMember: db.prepare(`SELECT DISTINCT s.* FROM arp_ships s LEFT JOIN arp_ship_crew w ON w.ship_id = s.id AND w.member IN (?, ?, ?)
      WHERE s.state < 8 AND (s.owner IN (?, ?) OR w.member IS NOT NULL) ORDER BY s.id`),
    owned: db.prepare("SELECT count(*) AS n FROM arp_ships WHERE state < 8 AND owner = ?"),
    deedItems: db.prepare(`SELECT i.item FROM arp_items i JOIN arp_containers k ON k.id = i.container_id WHERE k.character_id = ? AND i.item LIKE 'Ship Deed H9-%'`),
    deed: db.prepare("SELECT * FROM arp_ship_deeds WHERE num = ?"),
    deedsOf: db.prepare("SELECT num, valid, custody FROM arp_ship_deeds WHERE ship_id = ? ORDER BY num"),
    deedUse: db.prepare("UPDATE arp_ship_deeds SET ship_id = ?, valid = 1 WHERE num = ?"),
    deedVoid: db.prepare("UPDATE arp_ship_deeds SET valid = 0 WHERE ship_id = ? AND num <> ?"),
    custody: db.prepare("UPDATE arp_ship_deeds SET custody = ? WHERE num = ?"),
    here: db.prepare(`SELECT * FROM arp_ships WHERE state < 8 AND ((server = ? AND state IN (1, 2) AND (lease_server IS NULL OR lease_until < ?)) OR lease_server = ?) ORDER BY id`),
    lease: db.prepare("UPDATE arp_ships SET lease_server = ?, lease_until = ?, lease_rev = ?, wanted_by = NULL, wanted_until = NULL WHERE id = ?"),
    unlease: db.prepare("UPDATE arp_ships SET lease_server = NULL, lease_until = NULL WHERE id = ?"),
    renew: db.prepare("UPDATE arp_ships SET lease_until = ? WHERE lease_server = ?"),
    want: db.prepare("UPDATE arp_ships SET wanted_by = ?, wanted_until = ? WHERE id = ?"),
    wanted: db.prepare("SELECT id, wanted_by FROM arp_ships WHERE lease_server = ? AND lease_until >= ? AND wanted_until >= ?"),
    shipNumbers: db.prepare("SELECT id FROM arp_ships WHERE state = 8 AND server = ? ORDER BY id LIMIT ?"),
    shipNumber: db.prepare("INSERT INTO arp_ships (state, server, created_at, updated_at) VALUES (8, ?, ?, ?)"),
    deedNumbers: db.prepare("SELECT num FROM arp_ship_deeds WHERE ship_id IS NULL AND custody = ? ORDER BY num LIMIT ?"),
    deedNumber: db.prepare("INSERT INTO arp_ship_deeds (custody) VALUES (?)"),
    benchesPut: db.prepare("UPDATE arp_ships SET benches = ? WHERE id = ?"),
    put: db.prepare(`UPDATE arp_ships SET kind = ?, name = ?, owner = ?, owner_name = ?, deed = ?, state = ?, server = ?, map = ?, bay = ?, fuel = ?, due = ?, price = ?, empty = ?, guns = ?, orbit = ?, law = ?,
      way = ?, rev = rev + 1, updated_at = ? WHERE id = ?`),
    isPort: db.prepare("SELECT 1 FROM arp_ports WHERE server = ?"),
    claimed: db.prepare("UPDATE arp_ships SET claim_until = NULL WHERE id = ?"),
    guestsGone: db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ?"),
    owe: db.prepare("INSERT INTO arp_owed (member, amount, why, at) VALUES (?, ?, ?, ?)"),
    owed: db.prepare("SELECT * FROM arp_owed WHERE member IN (?, ?) ORDER BY id"),
    owedDel: db.prepare("DELETE FROM arp_owed WHERE id = ?"),
    crewOf: db.prepare("SELECT w.ship_id, w.name, w.rights FROM arp_ship_crew w JOIN arp_ships s ON s.id = w.ship_id WHERE w.member = ? AND s.state < 8 ORDER BY w.ship_id"),
    crewPut: db.prepare("INSERT OR IGNORE INTO arp_ship_crew (ship_id, member, name, rights) VALUES (?, ?, ?, ?)"),
    owedOf: db.prepare("SELECT amount, why, at FROM arp_owed WHERE member = ? ORDER BY id"),
    owedGone: db.prepare("DELETE FROM arp_owed WHERE member = ?"),
    bank: db.prepare("UPDATE arp_characters SET bank = bank + ?, rev = rev + 1, updated_at = ? WHERE id = ?"),
    find: db.prepare(`SELECT * FROM arp_ships WHERE state <> 8 AND (name LIKE ? ESCAPE '\\' OR kind LIKE ? ESCAPE '\\' OR owner_name LIKE ? ESCAPE '\\') ORDER BY updated_at DESC LIMIT 200`),
  };
  // c<character> or s<ship> -> the last commit that wrote it: the server and its seq
  const last = new Map();

  // Whether a later commit of the same server has written it, or let it go, already.
  function overtaken(key, server, seq) {
    const l = last.get(key);
    return !!l && l.server === server && seq <= l.seq;
  }

  const wrote = (key, server, seq) => last.set(key, { server, seq });

  // Whether a save that names rev may write over cur: nobody else has written since the holder read it.
  const current = (rev, cur) => Number.isSafeInteger(rev) && rev >= cur.lease_rev && rev <= cur.rev;

  const keys = (ch) => ["c" + ch.id, "a" + ch.account_id];
  const crewKeys = (ch) => [...keys(ch), ...factions.crewKey(ch)];
  const deedNum = (item) => {
    const m = DEED.exec(item);
    return m && deedName(Number(m[1])) === item ? Number(m[1]) : 0;
  };

  function view(sh, t) {
    const held = leasedBy(sh, t);
    return {
      id: sh.id, rev: sh.rev, kind: sh.kind, name: sh.name, owner: sh.owner, ownerName: sh.owner_name, deed: sh.deed, state: sh.state,
      server: sh.server, serverName: sh.server ? serverName(sh.server) : null, map: sh.map, bay: sh.bay, fuel: sh.fuel, due: sh.due, price: sh.price, empty: sh.empty, guns: sh.guns,
      claim: sh.claim_until === null ? null : Math.max(0, sh.claim_until - t),
      crew: q.crew.all(sh.id).map((w) => [w.member, w.name, w.rights]),
      cargo: q.cargo.all(sh.id).map((k) => [k.box, k.cell, k.item, k.num]),
      benches: benchesOf(sh),
      guests: c.guests(sh, t), // [a<account>, name, seconds]: with a pass to come aboard (arpspace.js)
      law: sh.law, // 1 a transponder is installed, 2 it is on, 4 impounded
      orbit: sh.orbit ? { server: sh.orbit, name: serverName(sh.orbit) } : null, // in open space, over that server
      way: sh.way ? JSON.parse(sh.way) : null, // in open space: the place it waits over, or the course it is on (wayOf)
      held: held ? { server: held, name: serverName(held), seconds: sh.lease_until - t } : null,
    };
  }

  function benchesOf(sh) {
    try {
      const v = sh.benches ? JSON.parse(sh.benches) : [];
      return Array.isArray(v) ? v : [];
    } catch (e) {
      return [];
    }
  }

  // ---- what arp.js asks ---------------------------------------------------------------------------------------------

  // The ships that concern a character: its own, those it is crew of, and those whose valid deed it carries.
  function rows(ch) {
    const [a, b] = keys(ch);
    const found = new Map(q.ofMember.all(a, b, factions.crewKey(ch)[0] || a, a, b).map((sh) => [sh.id, sh]));
    for (const r of q.deedItems.all(ch.id)) {
      const d = q.deed.get(deedNum(r.item));
      const sh = d && d.valid === 1 && d.ship_id ? q.byId.get(d.ship_id) : null;
      if (sh && sh.state < RESERVED) found.set(sh.id, sh);
    }
    return [...found.values()].sort((x, y) => x.id - y.id);
  }

  const may = (ch, sh, right) => keys(ch).includes(sh.owner) || q.crew.all(sh.id).some((w) => crewKeys(ch).includes(w.member) && w.rights & right);

  const of = (ch, t) => rows(ch).map((sh) => view(sh, t));
  const owns = (ch) => q.owned.get("c" + ch.id).n > 0;

  // A character comes into a server's game: the deeds it carries are in that server's custody from now on.
  // What it is owed goes into its bank account.
  function arrive(account, ch, server, t) {
    for (const o of q.owed.all(...keys(ch))) {
      q.bank.run(o.amount, t, ch.id);
      q.owedDel.run(o.id);
      record(account, ch, server, "owed", { amount: o.amount, why: o.why });
    }
    for (const r of q.deedItems.all(ch.id)) if (deedNum(r.item)) q.custody.run(server, deedNum(r.item));
  }

  // The items a save wants to write, without the deeds this server cannot have.
  function deeds(server, before, items, account, ch) {
    for (const [item, num] of items) {
      if (!item.startsWith("Ship Deed H9-")) continue;
      const n = deedNum(item);
      const d = n ? q.deed.get(n) : null;
      const why = !d || (d.ship_id && d.valid !== 1) ? "void" : num !== 1 ? "copies" : d.custody !== server && !before.includes(item) ? "never here" : null;
      if (!why) continue;
      if (why === "copies") items.set(item, 1);
      else items.delete(item);
      if (why !== "void") record(account, ch, server, "deed_refused", { item, num, why });
    }
    return items;
  }

  const asker = new Map(); // ship -> the character who asked for it last

  function renew(server, t) {
    const r = q.renew.run(t + s.leaseSeconds, server);
    return { ships: Number(r.changes), wanted: q.wanted.all(server, t, t).map((w) => ({ ship: w.id, by: w.wanted_by, name: serverName(w.wanted_by), who: asker.get(w.id) || "" })),
      off: q.offHere.all(server).map((o) => ({ ship: o.ship_id, member: o.member })) };
  }

  // ---- the commit ---------------------------------------------------------------------------------------------------

  function text(v, max, what) {
    if (typeof v !== "string" || v.length > max || !TEXT.test(v)) throw new HttpError(400, "bad_ship", what + ": at most " + max + " printable ASCII characters.");
    return v;
  }

  function number(v, max, what) {
    if (!whole(v, max)) throw new HttpError(400, "bad_ship", what + ": a whole number from 0 to " + max + ".");
    return v;
  }

  // Where a ship in open space waits, or is going (ARP_H9Ships, arp_h9_ships_keep_course), as text to keep:
  //   { over: 1 an adventure map of that game, 2 an adventure server, to: the map or the address, name }
  //   { course: 1 to 6 (a port or an adventure of that game, Join random's server, a port of another server, its orbit, its
  //     orbit and the transporter), until: when its cruise ends (unix time), paid: whether its fuel is paid, to, name }
  function wayOf(w) {
    const bad = () => new HttpError(400, "bad_ship", "way: { over: 1 or 2, to, name } or { course: 1 to 6, until, paid, to, name }.");
    if (!w || typeof w !== "object" || Array.isArray(w)) throw bad();
    const to = text(w.to, 32, "way.to"), name = text(w.name === undefined ? "" : w.name, 40, "way.name");
    if (!to) throw bad();
    if (w.over !== undefined) {
      if (![1, 2].includes(w.over) || w.course !== undefined) throw bad();
      return JSON.stringify({ over: w.over, to, name });
    }
    if (![1, 2, 3, 4, 5, 6].includes(w.course) || !whole(w.until, 2 ** 40) || typeof w.paid !== "boolean") throw bad();
    return JSON.stringify({ course: w.course, until: w.until, paid: w.paid, to, name });
  }

  // A ship's part of a commit, checked: what it creates and the function that writes it.
  function prepareShip(server, b, seq, t) {
    const sh = b && Number.isSafeInteger(b.id) ? q.byId.get(b.id) : null;
    if (sh && overtaken("s" + sh.id, server, seq)) return { made: { money: 0, items: 0 }, write: () => ({ id: sh.id, rev: sh.rev, skipped: true }) };
    if (!sh || sh.state === GONE) throw new HttpError(404, "no_ship", "No such ship.");
    const fresh = sh.state === RESERVED;
    // the answer to its last commit, which let the ship go, did not reach the server: it says so again
    const l = last.get("s" + sh.id);
    if (b.release === true && !fresh && !sh.lease_server && l && l.server === server) return { made: { money: 0, items: 0 }, write: () => ({ id: sh.id, rev: sh.rev, skipped: true }) };
    if ((fresh ? sh.server : sh.lease_server) !== server) throw new HttpError(409, "ship_not_held", "This server does not have ship " + sh.id + ".");
    if (b.kind === undefined && b.release === true && !fresh) return { made: { money: 0, items: 0 }, write: () => { q.unlease.run(sh.id); wrote("s" + sh.id, server, seq); return { id: sh.id, rev: sh.rev }; } };

    if (!fresh && !current(b.rev, sh)) throw new HttpError(409, "ship_not_held", "Ship " + sh.id + " was elsewhere since this server read it.");
    const v = {
      kind: text(b.kind, 32, "kind"), name: text(b.name, 32, "name"), owner: text(b.owner, 16, "owner"), ownerName: text(b.ownerName, 32, "ownerName"),
      state: b.state, map: text(b.map, 32, "map"), bay: number(b.bay, 999, "bay"), fuel: number(b.fuel, 1000000, "fuel"), due: number(b.due, 2 ** 40, "due"),
      price: number(b.price, s.moneyMax, "price"), empty: number(b.empty, 2 ** 40, "empty"), guns: text(b.guns === undefined ? sh.guns : b.guns, 12288, "guns"), deed: b.deed,
    };
    const credit = number(b.credit === undefined ? 0 : b.credit, v.state === GONE && sh.owner ? sh.price : 0, "credit");
    const note = text(b.note === undefined ? "" : b.note, 160, "note");
    if (!v.kind || !v.name) throw new HttpError(400, "bad_ship", "A ship has a kind and a name.");
    if (![STASHED, DOCKED, RECALLED, GONE].includes(v.state)) throw new HttpError(400, "bad_ship", "state: 0 stashed, 1 docked, 2 recalled, 9 scuttled.");
    if (v.owner && !MEMBER.test(v.owner)) throw new HttpError(400, "bad_ship", "owner: c<character>, a<account> or empty.");
    // docked means docked here; a ship that is recalled stays where it was until then
    const where = v.state === DOCKED ? server : v.state === RECALLED ? sh.server || server : null;
    // only a ship in open space is in orbit, and of a server that can be a port
    let orbit = b.orbit === undefined ? sh.orbit : b.orbit === null ? null : b.orbit === "here" ? server : text(b.orbit, 64, "orbit") || null;
    if (v.state !== DOCKED || v.map !== SPACE || (orbit && orbit !== sh.orbit && !q.isPort.get(orbit))) orbit = null;
    // and only a ship in open space waits over a place or is on a course; a server that does not send it leaves it as it is
    let way = b.way === undefined ? sh.way : b.way === null ? null : wayOf(b.way);
    if (v.state !== DOCKED || v.map !== SPACE) way = null;

    // a game on a player's own PC switches the transponder, and no more: installing, seizing and impounding are done in a port
    let law = b.law === undefined ? sh.law : number(b.law, 7, "law");
    if (listenOwner(server)) law = (sh.law & ~LAW_ON) | (law & LAW_ON);
    if (!(law & LAW_FITTED)) law &= ~LAW_ON;
    if (law & sh.law & LAW_HELD && v.state !== STASHED && v.state !== GONE) throw new HttpError(409, "impounded", "Ship " + sh.id + " is impounded.");

    // a new deed is one of this server's reserved numbers
    if (!Number.isSafeInteger(v.deed)) throw new HttpError(400, "bad_ship", "deed: its number.");
    if (v.deed !== sh.deed) {
      const d = q.deed.get(v.deed);
      if (!d || d.ship_id || d.custody !== server) throw new HttpError(409, "bad_deed", "That deed's number is not one of this server's.");
    }

    let crew = null;
    if (b.crew !== undefined) {
      if (!Array.isArray(b.crew) || b.crew.length > MAX_CREW) throw new HttpError(400, "bad_ship", "crew: at most " + MAX_CREW + ".");
      crew = new Map();
      for (const w of b.crew) {
        if (!Array.isArray(w) || !CREW.test(String(w[0])) || !whole(w[2], 65535)) throw new HttpError(400, "bad_ship", "crew: [member, name, rights].");
        crew.set(w[0], [text(w[1], 32, "a member's name"), w[2]]);
      }
    } else if (fresh) crew = new Map();
    // who was taken off from another server: left out, until this server's list is without him
    const known = [];
    if (crew) for (const o of q.offOf.all(sh.id, server)) if (!crew.delete(o.member)) known.push(o.member);

    let cargo = null;
    let made = 0;
    if (b.cargo !== undefined) {
      if (!Array.isArray(b.cargo) || b.cargo.length > MAX_CELLS) throw new HttpError(400, "bad_ship", "cargo: at most " + MAX_CELLS + " cells.");
      const before = q.cargo.all(sh.id);
      const had = before.map((k) => k.item);
      const cells = new Map();
      for (const k of b.cargo) {
        if (!Array.isArray(k) || !whole(k[0], 99) || !whole(k[1], 9999) || !ITEM.test(String(k[2])) || !whole(k[3], s.itemMax) || !k[3]) throw new HttpError(400, "bad_ship", "cargo: [box, cell, item, count].");
        if (!deeds(server, had, new Map([[k[2], k[3]]]), null, null).size) continue;
        cells.set(k[0] + " " + k[1], k);
      }
      cargo = [...cells.values()];
      made = cargo.reduce((n, k) => n + k[3], 0) - before.reduce((n, k) => n + k.num, 0);
    }
    // the crafting benches aboard: each one is an item set down
    let benches = null;
    if (b.benches !== undefined) {
      const bad = () => new HttpError(400, "bad_ship", "benches: at most " + MAX_BENCHES + " of [slot 1 to " + MAX_BENCHES + ", kind, owner, name, x, y, z, yaw 0 to 359].");
      if (!Array.isArray(b.benches) || b.benches.length > MAX_BENCHES) throw bad();
      const slots = new Set();
      benches = b.benches.map((w) => {
        if (!Array.isArray(w) || w.length !== 8 || !Number.isSafeInteger(w[0]) || w[0] < 1 || w[0] > MAX_BENCHES || slots.has(w[0]) || !BENCH_KIND.test(String(w[1]))) throw bad();
        if (typeof w[2] !== "string" || (w[2] && !MEMBER.test(w[2])) || !w.slice(4, 7).every((x) => Number.isSafeInteger(x) && Math.abs(x) <= FAR) || !whole(w[7], 359)) throw bad();
        slots.add(w[0]);
        return [w[0], w[1], w[2], text(w[3], 32, "a bench's name"), w[4], w[5], w[6], w[7]];
      }).sort((x, y) => x[0] - y[0]);
      made += benches.length - benchesOf(sh).length;
    }
    if (v.state === GONE) {
      made -= cargo ? cargo.reduce((n, k) => n + k[3], 0) : q.cargo.all(sh.id).reduce((n, k) => n + k.num, 0);
      made -= benches ? benches.length : benchesOf(sh).length;
      cargo = [];
      crew = new Map();
      benches = [];
    }

    return {
      made: { money: credit, items: made },
      write() {
        if (credit) q.owe.run(sh.owner, credit, "scuttled " + sh.name, t);
        const changed = {};
        for (const [k, a, z] of [["name", sh.name, v.name], ["owner", sh.owner, v.owner], ["deed", sh.deed, v.deed], ["state", sh.state, v.state], ["server", sh.server, where], ["bay", sh.bay, v.bay], ["fuel", sh.fuel, v.fuel], ["orbit", sh.orbit, orbit], ["law", sh.law, law], ["way", sh.way, way]]) if (a !== z) changed[k] = [a, z];
        if (v.deed !== sh.deed) {
          q.deedUse.run(sh.id, v.deed);
          q.deedVoid.run(sh.id, v.deed);
        }
        if (v.state === GONE) q.deedVoid.run(sh.id, 0);
        if (v.owner !== sh.owner) {
          q.guestsGone.run(sh.id); // a new owner has guests of his own (arpspace.js)
          q.claimed.run(sh.id);
        }
        for (const m of known) q.offDel.run(sh.id, m);
        // a character that is no more (a CK, arpdeaths.js bury) is never written back, whatever the server's memory of the ship still has
        if (crew) for (const m of [...crew.keys()]) if (m[0] === "c" && !c.q.byId.get(Number(m.slice(1)))) crew.delete(m);
        if (crew) {
          const was = JSON.stringify(q.crew.all(sh.id).map((w) => [w.member, w.rights]).sort());
          const is = JSON.stringify([...crew].map(([m, w]) => [m, w[1]]).sort());
          if (was !== is) changed.crew = [...crew].map(([m, w]) => m + ":" + w[1]).join(" ");
          q.crewClear.run(sh.id);
          for (const [m, w] of crew) q.crewAdd.run(sh.id, m, w[0], w[1]);
        }
        if (cargo) {
          const diff = {};
          for (const k of q.cargo.all(sh.id)) diff[k.item] = (diff[k.item] || 0) - k.num;
          for (const k of cargo) diff[k[2]] = (diff[k[2]] || 0) + k[3];
          for (const k of Object.keys(diff)) if (!diff[k]) delete diff[k];
          if (Object.keys(diff).length) changed.items = diff;
          q.cargoClear.run(sh.id);
          for (const k of cargo) q.cargoAdd.run(sh.id, k[0], k[1], k[2], k[3]);
        }
        if (benches) {
          const was = JSON.stringify(benchesOf(sh));
          if (was !== JSON.stringify(benches)) changed.benches = benches.map((w) => w[0] + ":" + w[1] + ":" + (w[2] || "-")).join(" ");
          q.benchesPut.run(benches.length ? JSON.stringify(benches) : null, sh.id);
        }
        q.put.run(v.kind, v.name, v.owner, v.ownerName, v.deed, v.state, where, v.map, v.bay, v.fuel, v.due, v.price, v.empty, v.guns, orbit, law, way, t, sh.id);
        if (v.state === GONE || b.release === true) q.unlease.run(sh.id);
        else if (fresh) q.lease.run(server, t + s.leaseSeconds, 0, sh.id); // 0: the same commit again still follows
        wrote("s" + sh.id, server, seq);
        if (fresh || Object.keys(changed).length) record(null, null, server, fresh ? "ship_new" : "ship_save", { ship: sh.id, ...(note ? { note } : {}), ...(fresh ? { kind: v.kind, price: v.price } : {}), ...(credit ? { credit } : {}), ...changed });
        return { id: sh.id, rev: sh.rev + 1 };
      },
    };
  }

  router.post("/api/presence/arp/commit", async (req, res, rc) => {
    const { server, body, on } = await serverCall(req, rc, { write: true, player: false });
    const saves = body.saves === undefined ? [] : body.saves;
    const ships = body.ships === undefined ? [] : body.ships;
    if (!Array.isArray(saves) || saves.length > MAX_SAVES || !Array.isArray(ships) || ships.length > MAX_SHIPS || !(saves.length + ships.length)) throw new HttpError(400, "bad_request", "saves: at most " + MAX_SAVES + ", ships: at most " + MAX_SHIPS + ".");
    const seq = body.seq;
    if (!Number.isSafeInteger(seq) || seq < 1) throw new HttpError(400, "bad_request", "seq: a number that grows with every commit.");
    const t = now();
    let out;
    let buried;
    tx(() => {
      const parts = [];
      const seen = new Set();
      const once = (k) => {
        if (seen.has(k)) throw new HttpError(400, "bad_request", "A character or ship is in a commit once.");
        seen.add(k);
      };
      const made = { money: 0, items: 0, levels: 0 };
      const changed = new Set(); // the factions
      buried = false;
      for (const b of saves) {
        let p;
        let k;
        let ch = null;
        let account = null;
        let dead = false;
        try {
          if (!b || typeof b !== "object") throw new HttpError(400, "bad_request", "saves: objects.");
          account = playerAccount(server, b.id);
          ch = characterOrThrow(account, slotOf(b));
          once("c" + ch.id);
          if (overtaken("c" + ch.id, server, seq)) {
            parts.push({ kind: "saves", write: () => ({ id: b.id, slot: ch.slot, rev: ch.rev, skipped: true, containers: [] }) }); // an op in it was done, or is in the later one too
            continue;
          }
          mustHold(ch, server);
          dead = c.deaths.died(ch, b);
          k = factions.check(ch, b);
          p = prepare(account, ch, server, { ...b, bank: k.bank }, t, (rev, plan) => current(rev, ch) && plan.every((k) => k.rev <= k.cur.rev));
        } catch (e) {
          if (!(e instanceof HttpError) || e.code === "bad_request") throw e;
          p = { out: { status: e.status, body: { error: e.code, message: e.message } } };
        }
        if (p.out) {
          const { error, message } = p.out.body;
          parts.push({ kind: "saves", write: () => ({ id: b.id, error, message }) });
          continue;
        }
        for (const x of Object.keys(made)) made[x] += p.made[x];
        made.money += k.cost;
        parts.push({ kind: "saves", write: () => {
          const r = p.write();
          c.played(ch, server, on.stay, t);
          const op = factions.run(account, ch.id, k, server, t, changed);
          if (b.release === true) {
            c.q.unlease.run(ch.id);
            forget(ch);
            c.exited(ch, b.clean);
            record(account, ch, server, "release", { slot: ch.slot, ...(typeof b.clean === "boolean" ? { clean: b.clean } : {}) });
          }
          // the host of a local game: whether closing it now would be an unsafe leave (arp.js, the lease)
          else if (typeof b.hold === "boolean" && (b.hold ? 1 : 0) !== (ch.host_held || 0)) c.q.heldPut.run(b.hold ? 1 : 0, ch.id);
          wrote("c" + ch.id, server, seq);
          if (dead) {
            c.deaths.bury(account, ch.id, server, t);
            buried = true;
          }
          return { id: b.id, slot: ch.slot, ...r, ...(op ? { op } : {}), ...(dead ? { dead: true } : {}) };
        } });
      }
      for (const b of ships) {
        let p;
        try {
          p = prepareShip(server, b, seq, t);
          once("s" + b.id);
        } catch (e) {
          if (e instanceof HttpError) {
            for (const k of seen) if (k[0] === "c") c.loadedAgain(Number(k.slice(1))); // the game may load whoever is in it again
            out = { status: e.status, body: { error: e.code, message: e.message, ship: b && b.id } };
            return;
          }
          throw e;
        }
        made.items += p.made.items;
        made.money += p.made.money;
        parts.push({ kind: "ships", write: p.write });
      }
      out = overCap(server, t, made);
      if (out) return;
      const done = { ok: true, saves: [], ships: [] };
      for (const p of parts) done[p.kind].push(p.write());
      if (changed.size) done.factions = factions.views(changed);
      out = { status: 200, body: done };
    });
    if (buried) c.deaths.heirs();
    rc.json(out.status, out.body);
  }, { csrf: false });

  // ---- the hold -----------------------------------------------------------------------------------------------------

  router.post("/api/presence/arp/ships/here", async (req, res, rc) => {
    const { server, body, on } = await serverCall(req, rc, { write: true, player: false, maxBytes: 4096 });
    const t = now();
    let out;
    tx(() => {
      const list = q.here.all(server, t, server).filter((sh) => !on.why || sh.lease_server === server); // off the central maps it gets no ship that it does not have
      for (const sh of list) {
        // in the middle of a map a ship this server has keeps its lease_rev: a commit on its way names a rev from before
        const kept = sh.lease_server === server && body.start !== true;
        q.lease.run(server, t + s.leaseSeconds, kept ? sh.lease_rev : sh.rev, sh.id);
        c.landed(sh.id, server);
        if (!kept) q.offClear.run(sh.id); // it reads the crew as it is now
        for (const d of q.deedsOf.all(sh.id)) if (q.cargo.all(sh.id).some((k) => k.item === deedName(d.num))) q.custody.run(server, d.num);
      }
      out = list.map((sh) => ({ ...view(q.byId.get(sh.id), t), kept: sh.lease_server === server }));
    });
    rc.json(200, { ok: true, ships: out, trips: c.trips(server, t) });
  }, { csrf: false });

  router.post("/api/presence/arp/ships/numbers", async (req, res, rc) => {
    const { server } = await serverCall(req, rc, { write: true, player: false, maxBytes: 4096 });
    const t = now();
    let out;
    tx(() => {
      while (q.shipNumbers.all(server, NUMBERS).length < NUMBERS) q.shipNumber.run(server, t, t);
      while (q.deedNumbers.all(server, NUMBERS).length < NUMBERS) q.deedNumber.run(server);
      out = { ok: true, ships: q.shipNumbers.all(server, NUMBERS).map((r) => r.id), deeds: q.deedNumbers.all(server, NUMBERS).map((r) => r.num) };
    });
    rc.json(200, out);
  }, { csrf: false });

  router.post("/api/presence/arp/ships/list", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: false });
    const t = now();
    const ch = characterOrThrow(account, slotOf(body));
    mustHold(ch, server);
    rc.json(200, { ok: true, ships: of(ch, t) });
  }, { csrf: false });

  router.post("/api/presence/arp/ships/claim", async (req, res, rc) => {
    const { server, body, account, on } = await serverCall(req, rc, { write: true });
    const t = now();
    let out;
    tx(() => {
      const ch = characterOrThrow(account, slotOf(body));
      mustHold(ch, server);
      const sh = rows(ch).find((x) => x.id === body.ship);
      if (!sh) throw new HttpError(404, "no_ship", "That ship does not concern this character.");
      if (on.why && sh.lease_server !== server) throw c.offList(on, server, t);
      const holder = leasedBy(sh, t);
      if (holder && holder !== server) {
        const asked = (body.ask === true && may(ch, sh, sh.claim_until === null ? RIGHT_STASH : 65535)) || (body.ask === "stashed" && sh.state === STASHED);
        if (asked) {
          q.want.run(server, t + WANTED_SECONDS, sh.id);
          if (asker.size > 5000) asker.clear();
          asker.set(sh.id, ch.name);
        }
        out = { status: 409, body: { error: "elsewhere", message: sh.name + " is on " + serverName(holder) + ".", asked, ship: view(sh, t) } };
        return;
      }
      if (!holder && c.flying(sh, t)) {
        out = { status: 409, body: { error: "flying", message: sh.name + " is on its way with its crew.", asked: false, ship: view(sh, t) } };
        return;
      }
      q.lease.run(server, t + s.leaseSeconds, sh.rev, sh.id);
      for (const k of q.cargo.all(sh.id)) if (deedNum(k.item)) q.custody.run(server, deedNum(k.item));
      if (!holder) record(account, ch, server, "ship_claim", { ship: sh.id, state: sh.state, rev: sh.rev });
      out = { status: 200, body: { ok: true, ship: view(q.byId.get(sh.id), t) } };
    });
    rc.json(out.status, out.body);
  }, { csrf: false });

  router.post("/api/presence/arp/ships/crewoff", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const t = now();
    const member = CREW.test(String(body.member)) ? String(body.member) : null;
    if (!member) throw new HttpError(400, "bad_request", "member: c<character>, a<account> or fac:<faction>.");
    let out;
    tx(() => {
      const ch = characterOrThrow(account, slotOf(body));
      mustHold(ch, server);
      const sh = Number.isSafeInteger(body.ship) ? q.byId.get(body.ship) : null;
      if (!sh || sh.state >= RESERVED) throw new HttpError(404, "no_ship", "No such ship.");
      if (!may(ch, sh, RIGHT_CREW)) throw new HttpError(403, "no_right", "This character may not change the crew of that ship.");
      const holder = leasedBy(sh, t);
      if (holder === server) throw new HttpError(409, "is_here", "This server has that ship, and its crew list.");
      const was = q.crew.all(sh.id).find((w) => w.member === member);
      if (was) {
        q.crewDel.run(sh.id, member);
        q.crewTouch.run(t, sh.id);
        // a hold that ran out still writes, until another server takes the ship
        if (sh.lease_server) q.offPut.run(sh.id, member, sh.lease_server, t);
        record(account, ch, server, "ship_crewoff", { ship: sh.id, member, name: was.name, rights: was.rights, on: holder || sh.server });
      }
      const host = holder && sh.state === DOCKED && sh.map === SPACE ? listenOwner(holder) : 0;
      const ends = !!host && !q.charactersOf.all(host).some((x) => may(x, sh, RIGHT_BOARD));
      if (ends) {
        q.outOf.run(t, sh.id);
        last.delete("s" + sh.id);
        record(account, ch, server, "ship_out", { ship: sh.id, game: (accounts.getById(host) || {}).username || host });
      }
      out = { ok: true, member, off: !!was, ended: ends, ship: view(q.byId.get(sh.id), t) };
    });
    rc.json(200, out);
  }, { csrf: false });

  router.post("/api/presence/arp/ships/find", async (req, res, rc) => {
    const { body } = await serverCall(req, rc, { write: false });
    const a = typeof body.text === "string" && body.text.length <= 64 ? accounts.getByUsername(body.text.trim()) : null;
    if (!a) throw new HttpError(404, "not_found", "No HAVOC 9 account of that name.");
    rc.json(200, { ok: true, member: "a" + a.id, name: a.username });
  }, { csrf: false });

  // ---- H9's site admins ---------------------------------------------------------------------------------------------

  function shipById(raw) {
    const sh = /^\d{1,15}$/.test(String(raw)) ? q.byId.get(Number(raw)) : null;
    if (!sh || sh.state === RESERVED) throw new HttpError(404, "not_found", "No such ship.");
    return sh;
  }

  router.get("/api/presence/arp/admin/ships", siteAdmin(async (req, res, rc) => {
    const like = "%" + String(rc.query.get("q") || "").trim().slice(0, 64).replace(/[\\%_]/g, (x) => "\\" + x) + "%";
    const t = now();
    rc.json(200, { ok: true, ships: q.find.all(like, like, like).map((sh) => {
      const { crew, cargo, guns, ...v } = view(sh, t);
      return { ...v, crew: crew.length, items: cargo.reduce((n, k) => n + k[3], 0), updated: iso(sh.updated_at) };
    }) });
  }));

  router.get("/api/presence/arp/admin/ships/:id", siteAdmin(async (req, res, rc) => {
    const sh = shipById(rc.params.id);
    rc.json(200, { ok: true, ship: { ...view(sh, now()), deeds: q.deedsOf.all(sh.id).map((d) => ({ name: deedName(d.num), valid: d.valid === 1, server: d.custody })), created: iso(sh.created_at), updated: iso(sh.updated_at) } });
  }));

  router.post("/api/presence/arp/admin/ships/:id/release", siteAdmin(async (req, res, rc) => {
    const sh = shipById(rc.params.id);
    const t = now();
    const holder = leasedBy(sh, t);
    q.unlease.run(sh.id);
    last.delete("s" + sh.id);
    if (holder) record(null, null, holder, "admin_edit", { by: rc.account.username, what: "ship release", ship: sh.id });
    if (audit) audit.record({ actor: rc.account, action: "arp.ship.release", target: null, targetName: sh.name, subject: "central ARP ship " + sh.id, detail: holder });
    rc.json(200, { ok: true, released: !!holder, ship: view(q.byId.get(sh.id), t) });
  }));

  // A character that died for good (arpdeaths.js bury), before it is deleted: off the crew of every ship, as crewoff takes somebody off.
  // A server that has one of the ships is told in its renews ("off"), and a ship in open space leaves the game of a player none of whose
  // characters may board it now. What was owed to the character goes too. What it had is the grave's, so that a restore gives it back (back)
  function gone(account, ch, server, t) {
    const member = "c" + ch.id;
    const crew = q.crewOf.all(member);
    for (const w of crew) {
      const sh = q.byId.get(w.ship_id);
      const holder = leasedBy(sh, t);
      q.crewDel.run(sh.id, member);
      q.crewTouch.run(t, sh.id);
      if (sh.lease_server) q.offPut.run(sh.id, member, sh.lease_server, t);
      record(account, ch, server, "ship_crewoff", { ship: sh.id, member, name: w.name, rights: w.rights, on: holder || sh.server, dead: true });
      const host = holder && sh.state === DOCKED && sh.map === SPACE ? listenOwner(holder) : 0;
      if (host && !q.charactersOf.all(host).some((x) => x.id !== ch.id && may(x, sh, RIGHT_BOARD))) {
        q.outOf.run(t, sh.id);
        last.delete("s" + sh.id);
        record(account, ch, server, "ship_out", { ship: sh.id, game: (accounts.getById(host) || {}).username || host });
      }
    }
    const owed = q.owedOf.all(member);
    q.owedGone.run(member);
    return { crew: crew.map((w) => [w.ship_id, w.name, w.rights]), owed: owed.map((o) => [o.amount, o.why, o.at]) };
  }

  // A character back from its grave (arpdeaths.js rise): its places in crews, on the ships that are still there and that no server holds
  // (a server that holds one writes its own list over it: there the owner takes him on again), and what was owed to it. The ships it is not back on
  function back(id, kept, t) {
    const member = "c" + id;
    const missed = [];
    for (const [ship, name, rights] of Array.isArray(kept.crew) ? kept.crew : []) {
      const sh = q.byId.get(ship);
      if (!sh || sh.state >= RESERVED) continue;
      if (sh.lease_server) {
        missed.push(ship);
        continue;
      }
      if (q.crewPut.run(sh.id, member, name, rights).changes) q.crewTouch.run(t, sh.id);
    }
    for (const [amount, why, at] of Array.isArray(kept.owed) ? kept.owed : []) q.owe.run(member, amount, why, at);
    return missed;
  }

  // left: a ship has flown to another server (arptravel.js), and no commit of before counts any more
  return { gone, back, view, of, rows, may, isOwner: (ch, sh) => keys(ch).includes(sh.owner), owns, arrive, deeds, renew, mayLaunch: (ch, sh) => may(ch, sh, RIGHT_LAUNCH), left: (id) => last.delete("s" + id) };
}
