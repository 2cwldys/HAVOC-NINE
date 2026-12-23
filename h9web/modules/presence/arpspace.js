// arpspace.js -- ships of HAVOC 9's central roleplay store (arpships.js) in open space, and how people get aboard a ship from
// the game's menu. docs\ARP_CENTRAL.txt is the guide.
//
// A ship in open space is docked on the map SPACE of a game that somebody runs on his own PC (Create Game, enroll.js), or of
// nobody's: then it waits as it was saved, and whoever of its crew comes aboard next runs it. Friends reach that game through
// the relay (p2p\lib\service.js): the PC needs no open port, and its address is told to nobody.
//
// The game servers' calls, signed as all of arp.js's:
//   POST /api/presence/arp/space/open      { id, slot, ship }          the player who runs this game takes that ship into it
//   POST /api/presence/arp/space/relay     { id, password }            the relay's side for this game: { udp, flow, key }, flow as text: a plugin has no number that long.
//                                                                      password: the game's own while it runs a ship (ARP_H9Ships, arp_h9_ships_password)
//   POST /api/presence/arp/space/invite    { id, slot, ship, guest | text }   a guest pass: a player here, or an account by its name
//   POST /api/presence/arp/space/uninvite  { id, slot, ship, member }   member "all": every pass of that ship at once -> { removed }
//   POST /api/presence/arp/space/down      { id, slot, ship }          a player aboard goes down to the server the ship is over
// A player's own game asks these two with its link token (lib\link.js) as a Bearer. They answer 200 and plain text, a line of
// quoted words each, as the game's menu reads its files:
//   POST /api/presence/arp/my/ships   {}
//       "H9SHIPS" "1" "<account>"
//       "character" "<slot>" "<name>" "<ships it may board>"
//       "ship" "<number>" "<slot, 0 for a guest>" "<character>" "<owner|crew|guest>" "<join|none>" "<name>" "<where>" "<fuel>"
//   POST /api/presence/arp/my/join    { ship, slot }
//       "H9JOIN" "1" "connect" "<address>" "<server's name>"    it is docked there
//       "H9JOIN" "1" "relay" "<relay>" "<flow>" "<key>" "<address>" "<whose game>" ["<password>"]   it is in space, in that player's game
//       "H9JOIN" "1" "host" "<number>" "<map>"                  it is in space with nobody: run it yourself
//       "H9JOIN" "1" "wait" "<seconds>" "<why>"                 ask again then
//       "H9JOIN" "1" "no" "<why>"
//   or "H9LINK" "1" "no": the token is nobody's.
//
// Who may come aboard: the owner, crew with the right to board, guests with a pass, and whoever is in the owner's squad (arpsquads.js), as a guest. A pass is an account's, for
// GUEST_SECONDS, and is good for the hold too. A pass taken back is gone at once here; the server that has the ship hears it with its next renew (passes: every
// pass of each ship it has, so it drops the others), and so does every server that has the ship's papers when it asks for them again. A guest comes aboard only where somebody already has the ship. Whoever joins
// a game whose map is open space and is none of these, nor was aboard when it took off, gets no character there (gate). On an
// adventure the same game is open to anybody, while its ship waits in space.
//
// In orbit: a ship in open space that is over a server (orbit, written by the game that has the ship, or by a departure that
// needs no bay, arptravel.js). Its crew and guests go down by the transporter: their games connect to that server and the
// claim says aboard with place 2, which is not a place in the ship but the server's transporter. From there up it is the
// same way as from the menu (my/join). The ship waits in orbit when everybody is down.
//
// THE PASSWORD of a ship's game. A player's own game that runs his ship has a password of its own (ARP_H9Ships), so that nobody who finds
// it elsewhere gets in. It comes with the call that opens the relay and is kept here, in memory only, while the relay carries that game;
// it is never written to the database or the log. The answer that lets somebody in through the relay carries it as its last word, here
// and in arpfollow.js, and only then: whoever else asks is told "no" or "wait" as before. A password that the player set for his own game
// himself (an adventure he goes to through a city's gate) comes the same way.
//
// Two people of the crew who want the same empty ship at once: the first is told to run it and the other to wait (a trip to
// SPACE with the first as its pilot). His game has no address before it is up, so his place in it waits under OWN. The trip
// is also how a ship leaves a port for open space (arptravel.js): the pilot runs the game, and the others aboard come after
// him.

export const SPACE = "h9_tsrp_space";
const OWN = "own";
const STASHED = 0, DOCKED = 1;
const RIGHT_BOARD = 1, RIGHT_CREW = 64; // ApolloRP_H9Ships.inc
const GUEST_SECONDS = 21600, MAX_GUESTS = 32, BOARD_SECONDS = 300, HOST_SECONDS = 180, SILENT_SECONDS = 25, MAX_LIST = 40;

export function createArpSpace(c) {
  const { db, router, tx, HttpError, now, record, serverCall, playerAccount, slotOf, characterOrThrow, mustHold, leasedBy, ships, port, serverName, accounts, limit, ipKey, peers, listenOwner, banned, s } = c;
  // in the same squad as the ship's owner: a guest, as with a pass
  const squadGuest = (account, sh) => !!(c.squads && c.squads.sharesSquad(account.id, sh.owner));
  const q = {
    ship: db.prepare("SELECT * FROM arp_ships WHERE id = ?"),
    characters: db.prepare("SELECT * FROM arp_characters WHERE account_id = ? ORDER BY slot"),
    open: db.prepare(`UPDATE arp_ships SET server = ?, bay = 1, lease_server = ?, lease_until = ?, lease_rev = rev, wanted_by = NULL, wanted_until = NULL WHERE id = ?`),
    others: db.prepare("UPDATE arp_ships SET server = NULL, lease_server = NULL, lease_until = NULL WHERE server = ? AND map = ? AND state = 1 AND id <> ?"),
    spaceAt: db.prepare("SELECT * FROM arp_ships WHERE server = ? AND lease_server = ? AND map = ? AND state = 1"),
    trip: db.prepare("SELECT * FROM arp_trips WHERE ship_id = ? AND until >= ?"),
    tripDel: db.prepare("DELETE FROM arp_trips WHERE ship_id = ?"),
    tripAdd: db.prepare("INSERT INTO arp_trips (ship_id, from_server, to_server, until, pilot) VALUES (?, '', ?, ?, ?)"),
    tripTo: db.prepare("UPDATE arp_trips SET to_server = ?, until = ? WHERE ship_id = ?"),
    // the server it flew to never took it: it is over that server, and the trip leads to the game of that account
    over: db.prepare(`UPDATE arp_ships SET server = NULL, map = ?, bay = 1, orbit = server, empty = 0, rev = rev + 1, lease_rev = rev + 1, wanted_by = NULL, wanted_until = NULL,
      updated_at = ? WHERE id = ?`),
    tripOver: db.prepare("UPDATE arp_trips SET to_server = ?, until = ?, pilot = ? WHERE ship_id = ?"),
    rides: db.prepare(`SELECT r.* FROM arp_trip_riders r JOIN arp_trips t ON t.ship_id = r.ship_id JOIN arp_characters c ON c.id = r.character_id
      WHERE r.ship_id = ? AND c.account_id = ? AND t.until >= ?`),
    guest: db.prepare("SELECT * FROM arp_ship_guests WHERE ship_id = ? AND account_id = ? AND until >= ?"),
    guests: db.prepare("SELECT * FROM arp_ship_guests WHERE ship_id = ? AND until >= ? ORDER BY account_id"),
    guestOf: db.prepare("SELECT s.* FROM arp_ship_guests g JOIN arp_ships s ON s.id = g.ship_id WHERE g.account_id = ? AND g.until >= ? AND s.state < 8 ORDER BY s.id"),
    guestPut: db.prepare(`INSERT INTO arp_ship_guests (ship_id, account_id, by_name, until, told) VALUES (?, ?, ?, ?, ?)
      ON CONFLICT (ship_id, account_id) DO UPDATE SET by_name = excluded.by_name, until = excluded.until, told = excluded.told`),
    guestDel: db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ? AND account_id = ?"),
    guestsDel: db.prepare("DELETE FROM arp_ship_guests WHERE ship_id = ?"),
    held: db.prepare("SELECT id FROM arp_ships WHERE lease_server = ? AND state < 8 ORDER BY id LIMIT ?"),
    untold: db.prepare(`SELECT g.*, s.name FROM arp_ship_guests g JOIN arp_ships s ON s.id = g.ship_id
      WHERE g.told = 0 AND g.until >= ? AND s.state < 8 AND g.account_id IN (SELECT account_id FROM presence_online WHERE server = ? AND plugin_at IS NOT NULL)`),
    told: db.prepare("UPDATE arp_ship_guests SET told = 1 WHERE ship_id = ? AND account_id = ?"),
    boardPut: db.prepare(`INSERT INTO arp_boarding (account_id, character_id, ship_id, server, until) VALUES (?, ?, ?, ?, ?)
      ON CONFLICT (account_id) DO UPDATE SET character_id = excluded.character_id, ship_id = excluded.ship_id, server = excluded.server, until = excluded.until`),
    board: db.prepare("SELECT * FROM arp_boarding WHERE account_id = ? AND until >= ?"),
    boardDel: db.prepare("DELETE FROM arp_boarding WHERE account_id = ?"),
    pruneGuests: db.prepare("DELETE FROM arp_ship_guests WHERE until < ?"),
    pruneBoarding: db.prepare("DELETE FROM arp_boarding WHERE until < ?"),
  };

  const inSpace = (sh) => sh.state === DOCKED && sh.map === SPACE;
  const passwords = new Map(); // server -> the password of a ship's game, while the relay carries it
  const PASSWORD = /^[A-Za-z0-9]{1,32}$/;
  // the password of that game for one who is let in through the relay, empty when it has none
  function relayPassword(server) {
    if (!passwords.has(server)) return "";
    if (!peers || !peers.carries(server)) {
      passwords.delete(server);
      return "";
    }
    return passwords.get(server);
  }
  const accountName = (id) => (accounts.getById(id) || {}).username || "somebody";

  // ---- the game servers' calls ----------------------------------------------------------------------------------------

  // A game on a player's own PC, and the call is for that player.
  function ownGame(server, account) {
    if (listenOwner(server) !== account.id) throw new HttpError(403, "not_own_game", "Only the player who runs a game on his own PC does this.");
  }

  // The ship, when this character may say who comes aboard.
  function commanded(server, account, body) {
    const ch = characterOrThrow(account, slotOf(body));
    mustHold(ch, server);
    const sh = Number.isSafeInteger(body.ship) ? q.ship.get(body.ship) : null;
    if (!sh || sh.state > 7) throw new HttpError(404, "no_ship", "No such ship.");
    if (!ships.may(ch, sh, RIGHT_CREW)) throw new HttpError(403, "no_right", "This character may not invite anybody aboard that ship.");
    return { ch, sh };
  }

  router.post("/api/presence/arp/space/open", async (req, res, rc) => {
    const { server, body, account, on } = await serverCall(req, rc, { write: true });
    ownGame(server, account);
    const t = now();
    tx(() => {
      const ch = characterOrThrow(account, slotOf(body));
      mustHold(ch, server);
      const sh = Number.isSafeInteger(body.ship) ? q.ship.get(body.ship) : null;
      if (!sh || !inSpace(sh)) throw new HttpError(409, "not_in_space", "That ship is not in open space.");
      if (!ships.may(ch, sh, RIGHT_BOARD)) throw new HttpError(403, "no_right", "This character may not board that ship.");
      if (on.why && sh.lease_server !== server) throw c.offList(on, server, t);
      const holder = leasedBy(sh, t);
      if (holder && holder !== server) throw new HttpError(409, "elsewhere", sh.name + " is in " + accountName(listenOwner(holder)) + "'s game.");
      const trip = q.trip.get(sh.id, t);
      if (trip && trip.to_server === SPACE && trip.pilot !== account.id) throw new HttpError(409, "elsewhere", accountName(trip.pilot) + " is taking " + sh.name + " out.");
      q.others.run(server, SPACE, sh.id);
      q.open.run(server, server, t + s.leaseSeconds, sh.id);
      if (trip && trip.to_server === SPACE) q.tripTo.run(server, t + BOARD_SECONDS, sh.id);
      if (holder !== server) {
        ships.left(sh.id);
        record(account, ch, server, "ship_open", { ship: sh.id });
      }
    });
    rc.json(200, { ok: true });
  }, { csrf: false });

  router.post("/api/presence/arp/space/relay", async (req, res, rc) => {
    const { server, account, body } = await serverCall(req, rc, { write: true });
    ownGame(server, account);
    if (body.password !== undefined && (typeof body.password !== "string" || !PASSWORD.test(body.password))) throw new HttpError(400, "bad_request", "password: 1 to 32 letters and digits.");
    // web: that game takes browser players (1.75 on; a game that does not say so cannot show who is one, so it takes none)
    const r = peers ? peers.openServer(server, { id: account.id, name: account.username }, { web: body.web === 1 }) : null;
    if (!r) throw new HttpError(503, "no_relay", "havoc9.org's relay is not running, or is full.");
    if (body.password === undefined) passwords.delete(server);
    else passwords.set(server, body.password);
    rc.json(200, { ok: true, udp: r.udp, flow: String(r.flow), key: r.key });
  }, { csrf: false });

  router.post("/api/presence/arp/space/invite", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const here = body.guest !== undefined;
    const t = now();
    let out;
    tx(() => {
      const { ch, sh } = commanded(server, account, body);
      const a = here ? playerAccount(server, body.guest, body.guestAt ?? null) : typeof body.text === "string" && body.text.length <= 64 ? accounts.getByUsername(body.text.trim()) : null;
      if (!a) throw new HttpError(404, "not_found", "No HAVOC 9 account of that name.");
      if (a.id === account.id) throw new HttpError(400, "yourself", "That is you.");
      if (!q.guest.get(sh.id, a.id, t) && q.guests.all(sh.id, t).length >= MAX_GUESTS) throw new HttpError(409, "too_many", "At most " + MAX_GUESTS + " guests at a time.");
      // one who plays on this server is told by it
      q.guestPut.run(sh.id, a.id, ch.name, t + GUEST_SECONDS, here ? 1 : 0);
      record(account, ch, server, "ship_invite", { ship: sh.id, guest: a.username });
      out = { ok: true, member: "a" + a.id, name: a.username, seconds: GUEST_SECONDS };
    });
    rc.json(200, out);
  }, { csrf: false });

  router.post("/api/presence/arp/space/uninvite", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const all = body.member === "all";
    const m = /^a([1-9]\d{0,14})$/.exec(String(body.member));
    if (!m && !all) throw new HttpError(400, "bad_request", "member: a<account>, or all.");
    let removed = 0;
    tx(() => {
      const { ch, sh } = commanded(server, account, body);
      if (all) {
        const names = q.guests.all(sh.id, 0).map((g) => accountName(g.account_id));
        removed = Number(q.guestsDel.run(sh.id).changes);
        if (removed) record(account, ch, server, "ship_uninvite", { ship: sh.id, guests: names });
      } else if ((removed = Number(q.guestDel.run(sh.id, Number(m[1])).changes))) record(account, ch, server, "ship_uninvite", { ship: sh.id, guest: accountName(Number(m[1])) });
    });
    rc.json(200, { ok: true, removed });
  }, { csrf: false });

  // His character goes to that server by the transporter.
  function beam(ch, ship, server, t) {
    q.boardPut.run(ch.account_id, ch.id, ship, server, t + BOARD_SECONDS);
  }

  router.post("/api/presence/arp/space/down", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const t = now();
    let out;
    tx(() => {
      const ch = characterOrThrow(account, slotOf(body));
      mustHold(ch, server);
      const sh = Number.isSafeInteger(body.ship) ? q.ship.get(body.ship) : null;
      if (!sh || !inSpace(sh) || sh.server !== server || leasedBy(sh, t) !== server || !sh.orbit) throw new HttpError(409, "no_orbit", "That ship is in orbit of no server.");
      // his game is the one the others aboard play in: he goes with everybody, and the ship waits (ships/depart, orbit)
      if (listenOwner(server) === account.id) throw new HttpError(409, "own_game", "Whoever runs the game goes down with everybody.");
      const v = c.openPort(sh.orbit);
      if (!v) throw new HttpError(409, "port_closed", "That server is not open now.");
      if (v.max && v.humans >= v.max) throw new HttpError(409, "server_full", v.name + " is full.");
      beam(ch, sh.id, sh.orbit, t);
      record(account, ch, server, "ship_down", { ship: sh.id, to: sh.orbit });
      out = { ok: true, server: sh.orbit, name: v.name };
    });
    rc.json(200, out);
  }, { csrf: false });

  // ---- a player's own game --------------------------------------------------------------------------------------------

  const word = (v) => '"' + String(v === null || v === undefined ? "" : v).replace(/"/g, "'").replace(/[^\x20-\x7e]/g, "?").slice(0, 200) + '"';
  const line = (...words) => words.map(word).join(" ") + "\n";

  // The account whose game asks, or null.
  async function player(req, rc) {
    limit("gameCallsPerIp", ipKey(rc.ip));
    const m = /^Bearer ([A-Za-z0-9_-]{43})$/.exec(String(req.headers.authorization || ""));
    const account = m && typeof accounts.byLinkToken === "function" ? accounts.byLinkToken(m[1]) : null;
    if (!account || (typeof accounts.isBanned === "function" && accounts.isBanned(account))) return null;
    limit("gameCallsPerAccount", String(account.id));
    return account;
  }

  const answer = (rc, text) => rc.send(200, text, "text/plain; charset=utf-8", { "Cache-Control": "no-store" });

  // Where it is, in words, and whether somebody who may board it can get there from the menu.
  function place(sh, t, guest) {
    if (sh.state === STASHED) return ["stashed", false];
    if (sh.state !== DOCKED) return ["recalled", false];
    const holder = leasedBy(sh, t);
    const over = sh.orbit ? "in orbit of " + serverName(sh.orbit) : "open space";
    if (c.lost(sh, t)) return ["in orbit of " + serverName(sh.server), !guest];
    if (!inSpace(sh)) return [(sh.server ? serverName(sh.server) : "nowhere") + ", Bay " + sh.bay, !!(sh.server && port(sh.server))];
    const host = holder ? listenOwner(holder) : 0;
    return [host ? over + ", " + accountName(host) + " is aboard" : over, !guest || !!host];
  }

  router.post("/api/presence/arp/my/ships", async (req, res, rc) => {
    const account = await player(req, rc);
    if (!account) return answer(rc, line("H9LINK", 1, "no"));
    const t = now();
    let out = line("H9SHIPS", 1, account.username);
    const rows = [];
    let n = 0;
    const seen = new Set();
    const add = (sh, ...words) => rows.push({ sh, words });
    for (const ch of q.characters.all(account.id)) {
      let has = 0;
      for (const sh of ships.rows(ch)) {
        const owner = ships.isOwner(ch, sh);
        if (!owner && !ships.may(ch, sh, RIGHT_BOARD)) continue;
        has++;
        seen.add(sh.id);
        if (n++ >= MAX_LIST) continue;
        const [where, can] = place(sh, t, false);
        add(sh, ch.slot, ch.name, owner ? "owner" : "crew", can ? "join" : "none", where);
      }
      out += line("character", ch.slot, ch.name, has);
    }
    for (const sh of [...q.guestOf.all(account.id, t), ...(c.squads ? c.squads.shipsOf(account.id) : [])]) {
      if (seen.has(sh.id) || n++ >= MAX_LIST) continue;
      seen.add(sh.id);
      const [where, can] = place(sh, t, true);
      add(sh, 0, "", "guest", can ? "join" : "none", where);
    }
    // two ships of one name are told apart by the number of their deeds
    const label = (sh) => (rows.some((o) => o.sh.id !== sh.id && o.sh.name.toLowerCase() === sh.name.toLowerCase()) ? `${sh.name} (H9-${String(sh.deed).padStart(4, "0")})` : sh.name);
    for (const { sh, words: [slot, name, as, can, where] } of rows) out += line("ship", sh.id, slot, name, as, can, label(sh), where, sh.fuel);
    answer(rc, out);
  }, { csrf: false });

  // How that account gets aboard that ship now: the words of the answer.
  function way(account, ship, slot, t) {
    const no = (why) => ["no", why];
    let sh = q.ship.get(ship);
    if (!sh || sh.state > 7) return no("That ship is gone.");
    if (banned(account.id)) return no("Your account is banned.");
    // the character that was picked, or the first that may board it
    const mine = q.characters.all(account.id).filter((ch) => ships.may(ch, sh, RIGHT_BOARD));
    const ch = mine.find((x) => x.slot === slot) || mine[0] || null;
    // a guest comes as the character he plays now, or as his only one; otherwise he picks one when he is there
    const all = q.characters.all(account.id);
    const comes = ch || all.find((x) => leasedBy(x, t)) || (all.length === 1 ? all[0] : null);
    if (ch && c.lost(sh, t)) {
      q.over.run(SPACE, t, sh.id);
      q.tripOver.run(SPACE, t + HOST_SECONDS, account.id, sh.id);
      record(account, ch, null, "ship_over", { ship: sh.id, server: sh.server });
      sh = q.ship.get(ship);
    }
    const ride = q.rides.get(sh.id, account.id, t);
    if (!ch && !ride && !q.guest.get(sh.id, account.id, t) && !squadGuest(account, sh)) return no("This is " + (sh.owner_name || "somebody") + "'s ship, and you're not crew. Ask the owner for an invite.");
    if (sh.state === STASHED) return no(sh.name + " is stashed. Bring it out at a spacedock first.");
    if (sh.state !== DOCKED) return no(sh.name + " is being recalled. Meet it at the spacedock.");

    // one who was aboard when it left has his place already (arptravel.js)
    const aboard = (server) => { if (!ride) q.boardPut.run(account.id, comes ? comes.id : null, sh.id, server, t + BOARD_SECONDS); };
    if (c.lost(sh, t)) return no("Nobody of the crew is aboard " + sh.name + " now.");
    if (!inSpace(sh)) {
      const v = sh.server ? port(sh.server) : null;
      if (!v) return no(sh.name + " is docked at " + (sh.server ? serverName(sh.server) : "a port") + ", which can't be reached now.");
      aboard(sh.server);
      return ["connect", sh.server, v.name];
    }

    const holder = leasedBy(sh, t);
    const trip = q.trip.get(sh.id, t);
    if (holder) {
      const host = listenOwner(holder);
      if (host === account.id) {
        aboard(OWN);
        return ["host", sh.id, SPACE];
      }
      // his game crashed, or his line is down: the ship is free when its lease is over. The relay forgets a silent game after
      // a while (null); then the renew that did not come says it. A game that has just taken the ship has a fresh lease.
      const quiet = peers ? peers.silent(holder) : null;
      const late = sh.lease_until - t < s.leaseSeconds - s.renewSeconds - SILENT_SECONDS;
      if (quiet === null ? late : quiet > SILENT_SECONDS) return ["wait", 5, accountName(host) + "'s game does not answer. The ship is free in " + Math.max(1, sh.lease_until - t) + " seconds"];
      const r = peers && peers.carries(holder) ? peers.joinServer(holder, { id: account.id, name: account.username }, account.username) : null;
      if (!r) return ["wait", 5, "Waiting for " + accountName(host) + "'s game"];
      aboard(holder);
      const pw = relayPassword(holder);
      return ["relay", r.udp, r.flow, r.key, r.server, accountName(host), ...(pw ? [pw] : [])];
    }
    if (trip && trip.to_server === SPACE && trip.pilot !== account.id) return ["wait", 5, "Waiting for " + accountName(trip.pilot) + "'s game"];
    if (!ch) return no("Nobody of the crew is aboard " + sh.name + " now.");
    if (!trip || trip.to_server !== SPACE) {
      q.tripDel.run(sh.id);
      q.tripAdd.run(sh.id, SPACE, t + HOST_SECONDS, account.id);
    }
    aboard(OWN);
    return ["host", sh.id, SPACE];
  }

  router.post("/api/presence/arp/my/join", async (req, res, rc) => {
    const account = await player(req, rc);
    if (!account) return answer(rc, line("H9LINK", 1, "no"));
    const body = await rc.body();
    if (!Number.isSafeInteger(body.ship)) throw new HttpError(400, "bad_request", "ship: its number.");
    let out;
    tx(() => { out = way(account, body.ship, body.slot, now()); });
    answer(rc, line("H9JOIN", 1, ...out));
  }, { csrf: false });

  // Where he said in the menu that he is going, when this server is it.
  function boards(account, server, t) {
    const b = q.board.get(account.id, t);
    return b && (b.server === server || (b.server === OWN && listenOwner(server) === account.id)) ? b : null;
  }

  // ---- what arp.js and arpships.js ask --------------------------------------------------------------------------------

  return {
    beam,
    relayPassword,
    // for a ship as the calls answer it: who has a pass
    guests: (sh, t) => q.guests.all(sh.id, t).map((g) => ["a" + g.account_id, accountName(g.account_id), g.until - t]),
    // for the list of characters: the one that was picked in the menu for this server
    coming(account, server, t) {
      const b = boards(account, server, t);
      return b ? b.character_id : null;
    },
    // for a claim: the ship he comes to from the menu, once
    arrive(account, server, t) {
      const b = boards(account, server, t);
      if (!b) return null;
      q.boardDel.run(account.id);
      const sh = q.ship.get(b.ship_id);
      if (sh && b.server !== OWN && inSpace(sh) && sh.orbit === server) return { ship: sh.id, place: [2, 0, 0, 0, 0, 0], name: sh.name };
      return sh && (b.server === OWN ? inSpace(sh) : sh.state === DOCKED && sh.server === server) ? { ship: sh.id, place: [0, 0, 0, 0, 0, 0] } : null;
    },
    // for a claim: nobody plays in a ship in space who was not let aboard
    gate(account, ch, server, t) {
      const list = q.spaceAt.all(server, server, SPACE);
      if (!list.length || listenOwner(server) === account.id) return;
      if (list.some((sh) => ships.may(ch, sh, RIGHT_BOARD) || q.guest.get(sh.id, account.id, t) || q.rides.get(sh.id, account.id, t) || squadGuest(account, sh))) return;
      record(account, ch, server, "ship_refused", { ship: list[0].id });
      throw new HttpError(403, "not_invited", "This is " + (list[0].owner_name || "somebody") + "'s ship, and you're not crew. Ask the owner for an invite.");
    },
    // for renew: every pass of each ship this server has, so that one taken back elsewhere is gone there too: [[ship, [[a<account>, name, seconds]]]]
    passes: (server, t) => q.held.all(server, MAX_LIST).map((r) => [r.id, q.guests.all(r.id, t).map((g) => ["a" + g.account_id, accountName(g.account_id), g.until - t])]),
    // for renew: the invites of people who play on this server, once
    invites(server, t) {
      const list = q.untold.all(t, server).slice(0, 8);
      for (const g of list) q.told.run(g.ship_id, g.account_id);
      return list.map((g) => ({ member: "a" + g.account_id, ship: g.ship_id, name: g.name, by: g.by_name }));
    },
    sweep(t) {
      q.pruneGuests.run(t);
      q.pruneBoarding.run(t);
    },
  };
}
