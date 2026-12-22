// arptravel.js -- a ship of HAVOC 9's central roleplay store (arpships.js) flies from one server to another, and the people
// aboard come along. docs\ARP_CENTRAL.txt is the guide.
//
//   POST /api/presence/arp/ships/port    { map, kinds: [bsp], bays: [[bay, class, x, y, z]], closed }   this server's map, as a port
//   POST /api/presence/arp/ships/ports   { id, slot, ship, kind: { bsp, class, size: [x, y, z] } }      where that ship can go from here
//   POST /api/presence/arp/servers       { id, slot }                                                    the open servers (the way back from an adventure)
//   POST /api/presence/arp/adventures    { id, slot, room }                                              the open adventure servers (Join random)
//   POST /api/presence/arp/ships/depart  { id, slot, ship, rev, to, kind, fuel, orbit, riders: [[member, place, x, y, z, pitch, yaw]], course }
//
// A port is a server that havoc9.org authenticates and lists, that plays the map it named here, and that has no password.
// Its free bays are those no ship is docked in or on its way to (free: -1, no bay of it takes this ship).
//
// orbit: true. The ship does not land: it waits in open space, over that server, with nobody aboard (arpspace.js), and the
// characters aboard go down by the transporter. That needs no bay.
//
// The departure is one step: the ship leaves the books of the server that had it, with the fuel it used, is docked in a free
// bay of the other one, and the characters aboard are noted with their places in the ship. Nothing is written when there is
// no room any more. Who asks must be in play there with the right to fly the ship, and the server must have the ship, with
// nothing of it unwritten (rev is the one it has now). Asked again with the same rev, as by a server that never got the
// answer, it says the same once more and writes nothing.
//
// THE COURSE. A ship that takes off from a port into open space (to: SPACE) can carry a course: { kind, to, name }, where the
// pilot's own game flies it on through open space once it is there (ARP_H9Ships' cruise): kind 3 an adventure server Join random
// found, 4 a port to land at, 5 an orbit, 6 an orbit to beam down from; to that server's address. The claim of each character
// aboard names it beside the ship (aboard.course), and the game takes the first.
//
// The arrival. The other server hears of the ship with its next renew (arrivals), or with the claim of the first
// character that was aboard, and takes it as any ship that is docked at it (ships/here), which also names the people who are
// on their way (trips). Their characters' claims say aboard once, and the list of characters says which of them it is, so
// nobody has to choose. A departure to SPACE (arpspace.js) has no port: the pilot's own game, which is not up yet, takes the
// ship, and the trip leads there from then on. A server that does not take the ship within a renew and
// TAKE_SECONDS is not there: the ship counts as in orbit of it (lost), and the first of the crew who boards it from the menu
// runs it there, with the places of the people aboard (arpspace.js). It can be recalled as any other. A character goes the usual way: it is let go by the first server when the player leaves, and claimed by the second.

import { SPACE } from "./arpspace.js";

const BSP = /^[a-z0-9_][a-z0-9_./-]{0,63}$/i;
const COURSE_KINDS = [3, 4, 5, 6];
const ADDRESS = /^\d{1,3}(\.\d{1,3}){3}:\d{1,5}$/;
const DOCKED = 1;
const LIVE_SECONDS = 180; // a server that has not reported for this long is not up (presence's sessionTimeoutSeconds)
const ARRIVE_SECONDS = 300, TAKE_SECONDS = 30, MAX_BAYS = 32, MAX_KINDS = 32, MAX_RIDERS = 32;
// an adventure map as the gate lists them (ARP_H9Gate): adv_ at the start, and never a test map
export const adventureMap = (map) => typeof map === "string" && /^adv_[a-z0-9_-]+$/i.test(map) && !/test/i.test(map);

export function createArpTravel(c) {
  const { db, router, tx, HttpError, now, whole, record, serverCall, slotOf, characterOrThrow, mustHold, leasedBy, ships, port, reachable, listenOwner, s } = c;
  const q = {
    put: db.prepare(`INSERT INTO arp_ports (server, map, kinds, bays, closed, at) VALUES (?, ?, ?, ?, ?, ?)
      ON CONFLICT (server) DO UPDATE SET map = excluded.map, kinds = excluded.kinds, bays = excluded.bays, closed = excluded.closed, at = excluded.at`),
    get: db.prepare("SELECT * FROM arp_ports WHERE server = ?"),
    all: db.prepare("SELECT * FROM arp_ports WHERE server <> ? ORDER BY server"),
    taken: db.prepare("SELECT bay FROM arp_ships WHERE server = ? AND map = ? AND state IN (1, 2)"),
    ship: db.prepare("SELECT * FROM arp_ships WHERE id = ?"),
    go: db.prepare(`UPDATE arp_ships SET state = 1, server = ?, map = ?, bay = ?, orbit = ?, way = NULL, fuel = ?, due = 0, empty = 0, rev = rev + 1, lease_rev = rev + 1, lease_server = NULL, lease_until = NULL,
      wanted_by = NULL, wanted_until = NULL, updated_at = ? WHERE id = ?`),
    trip: db.prepare("INSERT INTO arp_trips (ship_id, from_server, to_server, until, pilot, course) VALUES (?, ?, ?, ?, ?, ?)"),
    gone: db.prepare("SELECT * FROM arp_trips WHERE ship_id = ? AND from_server = ? AND to_server = ? AND until >= ?"),
    way: db.prepare("SELECT * FROM arp_trips WHERE ship_id = ? AND pilot > 0 AND until >= ?"),
    tripDel: db.prepare("DELETE FROM arp_trips WHERE ship_id = ?"),
    rider: db.prepare("INSERT OR REPLACE INTO arp_trip_riders (character_id, ship_id, place) VALUES (?, ?, ?)"),
    riders: db.prepare("SELECT * FROM arp_trip_riders WHERE ship_id = ? ORDER BY character_id"),
    mine: db.prepare("SELECT r.*, t.to_server, t.pilot, t.course FROM arp_trip_riders r JOIN arp_trips t ON t.ship_id = r.ship_id WHERE r.character_id = ? AND t.until >= ?"),
    riderDel: db.prepare("DELETE FROM arp_trip_riders WHERE character_id = ?"),
    due: db.prepare(`SELECT t.ship_id FROM arp_trips t JOIN arp_ships s ON s.id = t.ship_id
      WHERE t.to_server = ? AND t.until >= ? AND s.server = t.to_server AND s.state = 1 AND s.lease_server IS NULL ORDER BY t.ship_id`),
    open: db.prepare("SELECT * FROM arp_trips WHERE to_server = ? AND until >= ? ORDER BY ship_id"),
    // the trip of a ship that was never taken stays: it says so (lost)
    prune: db.prepare(`DELETE FROM arp_trips WHERE until < ? AND NOT (pilot > 0 AND EXISTS (SELECT 1 FROM arp_ships s
      WHERE s.id = arp_trips.ship_id AND s.state = 1 AND s.server = arp_trips.to_server AND s.lease_server IS NULL))`),
    landed: db.prepare("UPDATE arp_trips SET pilot = 0 WHERE ship_id = ? AND to_server = ?"),
    never: db.prepare("SELECT 1 FROM arp_trips WHERE ship_id = ? AND to_server = ? AND pilot > 0 AND until <= ?"),
    character: db.prepare("SELECT * FROM arp_characters WHERE id = ?"),
    down: db.prepare(`SELECT b.character_id FROM arp_boarding b WHERE b.ship_id = ? AND b.server = ? AND b.until >= ? AND b.character_id IS NOT NULL ORDER BY b.character_id`),
    live: db.prepare("SELECT server, map FROM presence_servers WHERE last_report >= ? AND server <> ? ORDER BY server"),
  };

  const bad = (message) => new HttpError(400, "bad_request", message);

  // The course of a take-off into open space, as text to keep, or null
  function courseOf(c) {
    if (c === undefined || c === null) return null;
    const name = c && typeof c.name === "string" ? c.name.replace(/[\x00-\x1f\x7f]/g, "").slice(0, 48) : "";
    if (!c || typeof c !== "object" || !COURSE_KINDS.includes(c.kind) || typeof c.to !== "string" || !ADDRESS.test(c.to) || !name)
      throw bad("course: { kind: 3 to 6, to: the server's address, name }.");
    return JSON.stringify({ kind: c.kind, to: c.to, name });
  }

  function kindOf(k) {
    if (!k || typeof k !== "object" || !BSP.test(String(k.bsp)) || !whole(k.class, 9) || !Array.isArray(k.size) || k.size.length !== 3 || !k.size.every((n) => whole(n, 65535))) throw bad("kind: { bsp, class, size: [x, y, z] }.");
    return { bsp: k.bsp.toLowerCase(), class: k.class, size: k.size };
  }

  // The bays of a port that take the ship, how many of them are free, and the first free one.
  function room(p, kind) {
    const out = { fits: 0, free: 0, bay: 0 };
    if (!JSON.parse(p.kinds).includes(kind.bsp)) return out;
    const taken = new Set(q.taken.all(p.server, p.map).map((r) => r.bay));
    for (const [bay, cls, ...size] of JSON.parse(p.bays)) {
      if ((cls && kind.class > cls) || size.some((n, i) => n && kind.size[i] > n)) continue;
      out.fits++;
      if (taken.has(bay)) continue;
      out.free++;
      if (!out.bay) out.bay = bay;
    }
    return out;
  }

  // The port as it is now, or null.
  function openPort(p) {
    const v = p && !p.closed ? port(p.server) : null;
    return v && v.map === p.map ? { server: p.server, name: v.name, map: p.map, humans: v.humans || 0, max: v.max || 0, web: v.web ? 1 : 0 } : null;
  }

  // The character that asks, and the ship: docked here, this server's, and the character's to fly. A ship that is in orbit
  // of that server already stays where it is when everybody goes down: whoever may board it can do that.
  function flown(server, account, body, t) {
    const ch = characterOrThrow(account, slotOf(body));
    mustHold(ch, server);
    const sh = Number.isSafeInteger(body.ship) ? q.ship.get(body.ship) : null;
    if (!sh || sh.state !== DOCKED || sh.server !== server || leasedBy(sh, t) !== server) throw new HttpError(409, "ship_not_held", "That ship is not docked here.");
    const stays = body.orbit === true && sh.orbit && sh.orbit === body.to && ships.may(ch, sh, 1);
    if (!stays && !ships.mayLaunch(ch, sh)) throw new HttpError(403, "no_right", "This character may not fly that ship.");
    return { ch, sh };
  }

  // The answer to a departure that has already been written, or null.
  function again(server, account, body, t) {
    if (body.orbit === true) {
      const sh = Number.isSafeInteger(body.ship) ? q.ship.get(body.ship) : null;
      if (!sh || sh.state !== DOCKED || sh.map !== SPACE || sh.server || !sh.orbit || sh.orbit !== body.to || sh.rev !== body.rev + 1) return null;
      const ch = characterOrThrow(account, slotOf(body));
      mustHold(ch, server);
      const v = port(sh.orbit);
      const down = q.down.all(sh.id, sh.orbit, t);
      return down.some((r) => r.character_id === ch.id) ? { ok: true, server: sh.orbit, name: v ? v.name : sh.orbit, map: sh.map, bay: 0, seconds: ARRIVE_SECONDS, riders: down.map((r) => "c" + r.character_id) } : null;
    }
    const trip = Number.isSafeInteger(body.ship) && typeof body.to === "string" ? q.gone.get(body.ship, server, body.to, t) : null;
    const sh = trip && q.ship.get(body.ship);
    if (!sh || sh.server !== (body.to === SPACE ? null : body.to) || sh.rev !== body.rev + 1) return null;
    const ch = characterOrThrow(account, slotOf(body));
    mustHold(ch, server);
    if (!ships.mayLaunch(ch, sh)) return null;
    const v = sh.server ? port(sh.server) : { name: "open space" };
    return { ok: true, server: body.to, name: v ? v.name : sh.server, map: sh.map, bay: sh.bay, seconds: trip.until - t, riders: q.riders.all(sh.id).map((w) => "c" + w.character_id) };
  }

  router.post("/api/presence/arp/ships/port", async (req, res, rc) => {
    const { server, body } = await serverCall(req, rc, { write: true, player: false, maxBytes: 16384 });
    if (typeof body.map !== "string" || !/^[a-z0-9_-]{1,32}$/i.test(body.map)) throw bad("map: its name.");
    if (!Array.isArray(body.kinds) || body.kinds.length > MAX_KINDS || !body.kinds.every((k) => BSP.test(String(k)))) throw bad("kinds: at most " + MAX_KINDS + " ship files.");
    if (!Array.isArray(body.bays) || body.bays.length > MAX_BAYS || !body.bays.every((b) => Array.isArray(b) && b.length === 5 && b.every((n) => whole(n, 65535)) && b[0] > 0)) throw bad("bays: [bay, class, x, y, z], at most " + MAX_BAYS + ".");
    q.put.run(server, body.map.toLowerCase(), JSON.stringify(body.kinds.map((k) => k.toLowerCase())), JSON.stringify(body.bays), body.closed === true ? 1 : 0, now());
    rc.json(200, { ok: true });
  }, { csrf: false });

  router.post("/api/presence/arp/ships/ports", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: false });
    const kind = kindOf(body.kind);
    flown(server, account, body, now());
    const out = [];
    for (const p of q.all.all(server)) {
      const v = openPort(p);
      const r = v && room(p, kind);
      if (r) out.push({ ...v, free: r.fits ? r.free : -1 });
    }
    // those with a free bay first, and of them the fullest
    out.sort((x, y) => (y.free > 0) - (x.free > 0) || y.humans - x.humans || (x.name < y.name ? -1 : 1));
    rc.json(200, { ok: true, ports: out.slice(0, 48) });
  }, { csrf: false });

  // The roleplay servers that are open as ports, as a list for the way back from an adventure (ARP_H9Gate): no ship, no bay, only who is there
  router.post("/api/presence/arp/servers", async (req, res, rc) => {
    const { server } = await serverCall(req, rc, { write: false });
    const out = [];
    for (const p of q.all.all(server)) {
      const v = openPort(p);
      if (v) out.push(v);
    }
    out.sort((x, y) => y.humans - x.humans || (x.name < y.name ? -1 : 1));
    rc.json(200, { ok: true, servers: out.slice(0, 48) });
  }, { csrf: false });

  // The adventure servers that are open now, for Join random (ARP_H9Gate, ARP_H9Ships): authenticated, listed, playing an adventure
  // map that is not a test map, with room for `room` players (the one who asks and those tagged to him). Dedicated servers first,
  // as their match goes on when anybody leaves, then games that players run on their own PCs and announced; of each the fullest first.
  router.post("/api/presence/arp/adventures", async (req, res, rc) => {
    const { server, body } = await serverCall(req, rc, { write: false });
    const room = whole(body.room, 64) && body.room > 0 ? body.room : 1;
    const out = [];
    for (const r of q.live.all(now() - LIVE_SECONDS, server)) {
      if (!adventureMap(r.map)) continue;
      const v = reachable(r.server);
      if (!v || !adventureMap(v.map)) continue;
      const humans = v.humans || 0;
      if (v.max && v.max - humans < room) continue;
      out.push({ server: r.server, name: v.name, map: v.map, humans, max: v.max || 0, own: listenOwner(r.server) ? 1 : 0, web: v.web ? 1 : 0 });
    }
    out.sort((x, y) => x.own - y.own || y.humans - x.humans || (x.name < y.name ? -1 : 1));
    rc.json(200, { ok: true, servers: out.slice(0, 48) });
  }, { csrf: false });

  router.post("/api/presence/arp/ships/depart", async (req, res, rc) => {
    const { server, body, account } = await serverCall(req, rc, { write: true });
    const kind = kindOf(body.kind);
    if (!whole(body.fuel, 1000000)) throw bad("fuel: what the trip takes.");
    if (!Array.isArray(body.riders) || body.riders.length > MAX_RIDERS) throw bad("riders: at most " + MAX_RIDERS + ".");
    const t = now();
    let out;
    tx(() => {
      out = again(server, account, body, t);
      if (out) return;
      const { ch, sh } = flown(server, account, body, t);
      if (body.rev !== sh.rev) throw new HttpError(409, "conflict", "The ship was written since: ask again.");
      if (sh.fuel < body.fuel) throw new HttpError(409, "no_fuel", "The ship has not enough fuel.");
      const over = body.orbit === true;
      const up = !over && body.to === SPACE && sh.map !== SPACE;
      const p = up ? { server: null, map: SPACE } : typeof body.to === "string" && body.to !== server ? q.get.get(body.to) : null;
      const course = up ? courseOf(body.course) : null;
      const v = up ? { name: "open space" } : openPort(p);
      if (!v) throw new HttpError(409, "port_closed", "That server is not open as a port now.");
      const r = up || over ? { bay: 1 } : room(p, kind);
      if (!r.bay) throw new HttpError(409, r.fits ? "port_full" : "no_bay", r.fits ? "Every bay there is taken." : "No bay there takes this ship.");

      // only characters in play here: a server cannot send anybody else's anywhere
      const riders = new Map();
      for (const w of body.riders) {
        const m = Array.isArray(w) && w.length === 7 && /^c([1-9]\d{0,14})$/.exec(String(w[0]));
        if (!m || !w.slice(1).every((n) => typeof n === "number" && Number.isFinite(n) && Math.abs(n) < 65536)) throw bad("riders: [member, place, x, y, z, pitch, yaw].");
        const who = q.character.get(Number(m[1]));
        if (who && leasedBy(who, t) === server) riders.set(who.id, w.slice(1));
      }
      if (v.max && v.max - v.humans < riders.size) throw new HttpError(409, "server_full", v.name + " has no room for " + riders.size + (riders.size === 1 ? " player." : " players."));

      q.tripDel.run(sh.id);
      if (over) {
        q.go.run(null, SPACE, 1, body.to, sh.fuel - body.fuel, t, sh.id);
        for (const id of riders.keys()) c.beam(q.character.get(id), sh.id, body.to, t);
      } else {
        q.go.run(p.server, p.map, r.bay, null, sh.fuel - body.fuel, t, sh.id);
        q.trip.run(sh.id, server, body.to, t + ARRIVE_SECONDS, account.id, course);
        for (const [id, place] of riders) q.rider.run(id, sh.id, JSON.stringify(place));
      }
      ships.left(sh.id);
      record(account, ch, server, "ship_depart", { ship: sh.id, to: body.to, ...(over ? { orbit: true } : { bay: r.bay }), fuel: [sh.fuel, sh.fuel - body.fuel], riders: [...riders.keys()] });
      out = { ok: true, server: body.to, name: v.name, map: over ? SPACE : p.map, bay: over ? 0 : r.bay, seconds: ARRIVE_SECONDS, riders: [...riders.keys()].map((id) => "c" + id) };
    });
    rc.json(200, out);
  }, { csrf: false });

  // Whether his trip ends at this server: for the pilot of a ship on its way to open space, his own game.
  const leadsTo = (w, ch, server) => w.to_server === server || (w.to_server === SPACE && w.pilot === ch.account_id && listenOwner(server) === ch.account_id);

  return {
    openPort: (server) => openPort(q.get.get(server)),
    // for renew: the ships on their way to this server that it does not have yet
    arrivals: (server, t) => q.due.all(server, t).map((r) => r.ship_id),
    // for ships/here: who is still on the way
    trips: (server, t) => q.open.all(server, t)
      .map((r) => ({ ship: r.ship_id, seconds: r.until - t, riders: q.riders.all(r.ship_id).map((w) => ["c" + w.character_id, ...JSON.parse(w.place)]) }))
      .filter((r) => r.riders.length),
    // for the list of characters: whether this one comes to this server aboard a ship
    coming(ch, server, t) {
      const w = q.mine.get(ch.id, t);
      return !!w && leadsTo(w, ch, server);
    },
    // for a claim: the ship it comes with, once. Claimed anywhere else, it is not on its way any more.
    arrive(ch, server, t) {
      const w = q.mine.get(ch.id, t);
      if (!w) return null;
      q.riderDel.run(ch.id);
      if (!leadsTo(w, ch, server)) return null;
      return w.course ? { ship: w.ship_id, place: JSON.parse(w.place), course: JSON.parse(w.course) } : { ship: w.ship_id, place: JSON.parse(w.place) };
    },
    // for ships/here: the server has the ship now
    landed: (ship, server) => q.landed.run(ship, server),
    // whether it is on its way with its crew: nobody else gets it meanwhile
    flying(sh, t) {
      const w = sh.state === DOCKED && !sh.lease_server ? q.way.get(sh.id, t) : null;
      return !!w && (w.to_server === SPACE ? sh.map === SPACE : w.to_server === sh.server && !this.lost(sh, t));
    },
    // whether the server it flew to never took it
    lost: (sh, t) => sh.state === DOCKED && sh.map !== SPACE && !!sh.server && !sh.lease_server && !!q.never.get(sh.id, sh.server, t + ARRIVE_SECONDS - s.renewSeconds - TAKE_SECONDS),
    sweep: (t) => q.prune.run(t),
  };
}
