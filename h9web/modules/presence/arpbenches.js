// arpbenches.js -- the crafting benches that stand on the maps of HAVOC 9's central roleplay store (arp.js): the same on every
// central server, for good. docs\ARP_CRAFTING.txt is the guide. The plugin is ARP_H9Craft, which speaks through ARP_H9Central.
//
// A bench is put up by a player, who has one as an item, or by an admin of a game server. A player's goes with his save, as a
// change to a faction does (arpfactions.js, the op), so the item and the bench change places in one step:
//   op: { n, do: "bench", act: "put", kind, map, at: [x, y, z, yaw] }  the item is out of the save already; kind "craft", "gun", "medical"
//   op: { n, do: "bench", act: "take", bench: 12 }                  his own bench; the item is in the save already
//   op: { n, do: "bench", act: "turn", bench: 12, yaw: 90 }         his own bench, turned where it stands
//   answer: { n, ok: true, delta: 0, bench: 12 }                    or ok false with error and message: the game undoes the item
//
// For a game server:
//   POST /api/presence/arp/benches      { map }                                  -> { benches: [[num, x, y, z, yaw, kind, "c<character>" or "", name]] }
//   POST /api/presence/arp/benches/set  { num: 0, map, kind, at: [x, y, z, yaw] } -> { bench }    an admin puts one up that is nobody's
//   POST /api/presence/arp/benches/set  { num: 12, map, yaw: 90 }                 -> { bench }    an admin turns one, whosever it is
//   POST /api/presence/arp/benches/set  { num: 12, map }                          -> { bench }    an admin takes one away, whosever it is
// The game's admins are looked at by the game's server (arp_h9_bench_add, arp_h9_bench_remove); who did it is in arp_log with the server.
//
// How many: benchOwn of each kind of one account's characters on a map (else somebody could fill it with a new character for each bench),
// benchMap on a map in all (arpsettings.js), and none within APART units of another, for two servers may play the same map at once. A character that
// is gone takes its benches with it (ON DELETE CASCADE).

import { cleanMap } from "./modes.js";

const APART = 48, FAR = 65536;
const KIND = /^[a-z0-9_]{1,15}$/;

export function createArpBenches({ db, router, tx, HttpError, s, now, record, serverCall, listed }) {
  const q = {
    of: db.prepare("SELECT b.*, c.name, c.account_id FROM arp_benches b LEFT JOIN arp_characters c ON c.id = b.owner_id WHERE b.map = ? ORDER BY b.num"),
    get: db.prepare("SELECT * FROM arp_benches WHERE num = ?"),
    add: db.prepare("INSERT INTO arp_benches (map, x, y, z, yaw, kind, owner_id, server, at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"),
    account: db.prepare("SELECT account_id FROM arp_characters WHERE id = ?"),
    del: db.prepare("DELETE FROM arp_benches WHERE num = ?"),
    turn: db.prepare("UPDATE arp_benches SET yaw = ? WHERE num = ?"),
  };

  const yawOk = (v) => Number.isSafeInteger(v) && v >= 0 && v < 360;
  const whereOk = (at) => Array.isArray(at) && at.length === 4 && at.every((v) => Number.isSafeInteger(v) && Math.abs(v) <= FAR) && yawOk(at[3]);

  // Puts it up, or says why not: refuse(code, message) throws. owner: the character's number, or null
  function put(map, at, kind, owner, server, t, refuse) {
    const there = q.of.all(map);
    if (owner !== null) {
      const account = q.account.get(owner)?.account_id;
      const own = there.filter((b) => b.owner_id !== null && b.account_id === account && b.kind === kind);
      if (own.length >= s.benchOwn) refuse("has_one", own.some((b) => b.owner_id === owner) ? "You have such a bench on this map already. Pack it up first." : "Another character of yours has such a bench on this map already.");
    }
    if (there.length >= s.benchMap) refuse("full", "There are enough benches on this map.");
    if (there.some((b) => Math.hypot(b.x - at[0], b.y - at[1], b.z - at[2]) < APART)) refuse("too_near", "Another bench stands there.");
    return Number(q.add.run(map, at[0], at[1], at[2], at[3], kind, owner, server, t).lastInsertRowid);
  }

  // The op of a player (arpfactions.js): what it did, for its answer and the log
  function op(ch, o, server, t, refuse) {
    if (o.act === "put") {
      const map = cleanMap(o.map);
      if (!map || !whereOk(o.at)) refuse("bad_request", "That is no place for a bench.");
      if (!listed(map)) refuse("bad_map", "Benches are not kept on this map.");
      const kind = o.kind ?? "craft";
      if (typeof kind !== "string" || !KIND.test(kind)) refuse("bad_request", "That is no kind of bench.");
      const num = put(map, o.at, kind, ch.id, server, t, refuse);
      return { bench: num, log: { do: "put", bench: num, kind, map, at: o.at } };
    }
    if (o.act === "take" || o.act === "turn") {
      const b = Number.isSafeInteger(o.bench) ? q.get.get(o.bench) : null;
      if (!b) refuse("gone", "That bench is gone.");
      if (b.owner_id !== ch.id) refuse("not_yours", "That is not your bench.");
      if (o.act === "turn") {
        if (!yawOk(o.yaw)) refuse("bad_request", "It cannot be turned like that.");
        q.turn.run(o.yaw, b.num);
        return { bench: b.num, log: { do: "turn", bench: b.num, map: b.map, yaw: [b.yaw, o.yaw] } };
      }
      q.del.run(b.num);
      return { bench: b.num, log: { do: "take", bench: b.num, map: b.map } };
    }
    return refuse("bad_request", "act: put, turn or take.");
  }

  router.post("/api/presence/arp/benches", async (req, res, rc) => {
    const { body } = await serverCall(req, rc, { write: false, player: false });
    const map = cleanMap(body.map);
    if (!map) throw new HttpError(400, "bad_request", "map: the map's name.");
    rc.json(200, { ok: true, benches: q.of.all(map).map((b) => [b.num, b.x, b.y, b.z, b.yaw, b.kind, b.owner_id === null ? "" : "c" + b.owner_id, b.name || ""]) });
  }, { csrf: false });

  router.post("/api/presence/arp/benches/set", async (req, res, rc) => {
    const { server, body } = await serverCall(req, rc, { write: true, player: false });
    const map = cleanMap(body.map);
    if (!map || !Number.isSafeInteger(body.num) || body.num < 0) throw new HttpError(400, "bad_request", "num: 0 for a new one, or a bench's number; map: the map's name.");
    let num = body.num;
    tx(() => {
      const t = now();
      if (num) {
        const b = q.get.get(num);
        if (!b || b.map !== map) throw new HttpError(404, "not_found", "No such bench on that map.");
        if (body.yaw !== undefined) {
          if (!yawOk(body.yaw)) throw new HttpError(400, "bad_request", "yaw: 0 to 359.");
          q.turn.run(body.yaw, num);
          record(null, b.owner_id === null ? null : { id: b.owner_id }, server, "bench", { do: "turned", bench: num, map, yaw: [b.yaw, body.yaw] });
          return;
        }
        q.del.run(num);
        record(null, b.owner_id === null ? null : { id: b.owner_id }, server, "bench", { do: "removed", bench: num, map });
        return;
      }
      if (!whereOk(body.at) || !KIND.test(String(body.kind))) throw new HttpError(400, "bad_request", "at: [x, y, z, yaw]; kind: up to 15 small letters, digits and _.");
      if (!listed(map)) throw new HttpError(403, "bad_map", "Benches are not kept on this map.");
      num = put(map, body.at, body.kind, null, server, t, (code, message) => {
        throw new HttpError(409, code, message);
      });
      record(null, null, server, "bench", { do: "set", bench: num, map, at: body.at, kind: body.kind });
    });
    rc.json(200, { ok: true, bench: num });
  }, { csrf: false });

  return { op };
}
