// arpmaps.js -- the maps on which HAVOC 9's central roleplay store (arp.js) is open: a list of roleplay maps and a list of
// adventure maps. Anybody can make a map and fill it with easy money; on a map that is not listed the store is closed, and the
// server plays on its own ARP database there. Nothing else changes for that server: its authentication, its place in the
// server browser and its reports have nothing to do with these lists. docs\ARP_CENTRAL.txt, "The central maps", is the guide.
//
// For H9's site admins (the site, tools\central_debug):
//   GET    /api/presence/arp/maps         { on, roleplay: [entry], adventure: [entry], others: [{ map, kind, servers }] }
//   PUT    /api/presence/arp/maps/:map    { sums?, note? }   puts a map on its list, or changes its entry
//   DELETE /api/presence/arp/maps/:map    { map }            the name typed again
// An entry is { map, kind, sums, note, by, at, servers }. The name says which list a map is on (modes.js, as the game does).
// sums: SHA-256 of the map's file, at most MAX_SUMS; none: any file of that name. servers: those that reported the map in the
// last hour; others: the roleplay and adventure maps reported in that time that are on neither list.
// A change counts with the next call of a server. Each is one transaction with its line in arp_log ("admin_edit": by, what,
// map, before, after) and is in the audit log. The setting mapList 0 (arpsettings.js) opens the store on every map.
//
// Which map a server plays. Every call of ARP_H9Central names it: onMap, mapAt (when that map started, by the server's clock)
// and mapSum (the SHA-256 of its file, or ""). The server's report (index.js) names its map too, but the first one of a map
// comes some 15 seconds after its start: until then the report is the last map's. So the call's word counts, and once there is
// a report that was made after mapAt, the two have to agree. A plugin that sends no onMap is judged by the report alone.
//
// A stay is one map of one server, from its start to its end. While its map is listed the stay is written down (arp_stays, the
// last KEEP_STAYS of a server). A stay that is written down keeps what it has when its map is taken off the list: saves,
// releases, commits and renewals of what that server holds go on, also the last save of a map that comes after the next one
// has begun. It gets nothing new: no character and no ship that it does not hold. renew says closing, and the plugin ends
// central on that map after arp_h9_central_grace seconds, with everybody saved.

import { adventureMap, cleanMap, cleanText, roleplayMap } from "./modes.js";

const SUM = /^[0-9a-f]{64}$/;
const MAX_SUMS = 8, MAX_MAPS = 500, KEEP_STAYS = 2, SEEN_SECONDS = 3600;

export const kindOf = (map) => (adventureMap(map) ? "adventure" : roleplayMap(map) ? "roleplay" : null);

export function createArpMaps({ db, router, tx, HttpError, s, now, iso, record, siteAdmin, audit, serverName }) {
  const q = {
    get: db.prepare("SELECT m.*, a.username FROM arp_maps m LEFT JOIN accounts a ON a.id = m.by_id WHERE m.map = ?"),
    all: db.prepare("SELECT m.*, a.username FROM arp_maps m LEFT JOIN accounts a ON a.id = m.by_id ORDER BY m.map"),
    put: db.prepare(`INSERT INTO arp_maps (map, sums, note, by_id, at) VALUES (?, ?, ?, ?, ?)
      ON CONFLICT (map) DO UPDATE SET sums = excluded.sums, note = excluded.note, by_id = excluded.by_id, at = excluded.at`),
    del: db.prepare("DELETE FROM arp_maps WHERE map = ?"),
    count: db.prepare("SELECT count(*) AS n FROM arp_maps"),
    report: db.prepare("SELECT map, last_ts FROM presence_servers WHERE server = ?"),
    seen: db.prepare("SELECT server, map FROM presence_servers WHERE last_report >= ? AND map IS NOT NULL ORDER BY server"),
    stay: db.prepare("SELECT 1 FROM arp_stays WHERE server = ? AND stay = ?"),
    stayAdd: db.prepare("INSERT INTO arp_stays (server, stay, at) VALUES (?, ?, ?)"),
    stayDel: db.prepare("DELETE FROM arp_stays WHERE server = ? AND id NOT IN (SELECT id FROM arp_stays WHERE server = ? ORDER BY id DESC LIMIT ?)"),
  };

  const sumsOf = (row) => (row.sums ? row.sums.split(" ") : []);

  // Why the store is closed on that map, or null. sum undefined: only the name is asked for (a port)
  function closed(map, sum) {
    if (s.mapList === 0) return null;
    const row = map ? q.get.get(map) : null;
    if (!row) return (map || "This map") + " isn't on the central list";
    const sums = sumsOf(row);
    return sum === undefined || !sums.length || sums.includes(sum) ? null : "The file of " + map + " on this server isn't the one on the central list";
  }

  // The map a call is made from: { map, why, open, stay }. why: what keeps new characters out, or null. open: the stay may go on
  // with what it has. stay: "<map> <mapAt>", null when the call names no start (a plugin that sends no onMap).
  function from(server, body) {
    const r = q.report.get(server);
    let map = r ? r.map : null;
    let at = 0;
    let sum = "";
    let why = null;
    if (body.onMap !== undefined) {
      map = cleanMap(body.onMap);
      at = body.mapAt;
      sum = body.mapSum === undefined ? "" : String(body.mapSum).toLowerCase();
      if (!map || !Number.isSafeInteger(at) || at < 1 || at > body.ts || (sum && !SUM.test(sum))) {
        throw new HttpError(400, "bad_request", "onMap: the map's name; mapAt: when it started; mapSum: the SHA-256 of its file.");
      }
      if (s.mapList !== 0 && r && r.last_ts > at && r.map !== map) why = "This server reports another map than " + map;
    } else if (!r) return { map: null, why: null, open: true }; // it has never reported: arp.js refuses it for that
    why = why || closed(map, sum);
    const stay = map + " " + at;
    const known = !!q.stay.get(server, stay);
    if (!why && !known) {
      q.stayAdd.run(server, stay, now());
      q.stayDel.run(server, server, KEEP_STAYS);
    }
    return { map, why, open: !why || known, stay: at > 0 ? stay : null };
  }

  // ---- H9's site admins -----------------------------------------------------------------------------------------------

  const entry = (row) => ({ map: row.map, kind: kindOf(row.map), sums: sumsOf(row), note: row.note, by: row.username || null, at: iso(row.at) });

  function view() {
    const seen = new Map(); // map -> the servers on it
    for (const r of q.seen.all(now() - SEEN_SECONDS)) {
      if (!kindOf(r.map)) continue;
      if (!seen.has(r.map)) seen.set(r.map, []);
      seen.get(r.map).push({ server: r.server, name: serverName(r.server) });
    }
    const rows = q.all.all().map((row) => ({ ...entry(row), servers: seen.get(row.map) || [] }));
    const listed = new Set(rows.map((r) => r.map));
    return {
      on: s.mapList !== 0,
      roleplay: rows.filter((r) => r.kind === "roleplay"),
      adventure: rows.filter((r) => r.kind === "adventure"),
      others: [...seen].filter(([map]) => !listed.has(map)).map(([map, servers]) => ({ map, kind: kindOf(map), servers })).sort((a, b) => (a.map < b.map ? -1 : 1)),
    };
  }

  function nameOf(rc) {
    const map = cleanMap(rc.params.map);
    if (!map || map.endsWith(".bsp")) throw new HttpError(400, "bad_map", "A map's name, without folder and .bsp.");
    return map;
  }

  function log(rc, what, map, before, after) {
    record(null, null, null, "admin_edit", { by: rc.account.username, what: "map " + what, map, before, after });
    if (audit) audit.record({ actor: rc.account, action: "arp.map." + what, target: null, targetName: map, subject: "central ARP", detail: JSON.stringify({ before, after }) });
  }

  const told = (row) => (row ? { sums: sumsOf(row), note: row.note } : null);

  router.get("/api/presence/arp/maps", siteAdmin(async (req, res, rc) => {
    rc.json(200, { ok: true, ...view() });
  }));

  router.put("/api/presence/arp/maps/:map", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const map = nameOf(rc);
    if (!kindOf(map)) throw new HttpError(400, "bad_map", "Apollo RP plays on roleplay maps (rp_ or tsrp_ in the name) and adventure maps (adv_ at its start) only.");
    if (body.sums !== undefined && (!Array.isArray(body.sums) || body.sums.length > MAX_SUMS || !body.sums.every((x) => typeof x === "string" && SUM.test(x.toLowerCase())))) {
      throw new HttpError(400, "bad_sums", "sums: at most " + MAX_SUMS + " SHA-256 of the map's file, 64 hex characters each.");
    }
    if (body.note !== undefined && body.note !== null && typeof body.note !== "string") throw new HttpError(400, "bad_request", "note: a text.");
    let out;
    tx(() => {
      const row = q.get.get(map);
      if (!row && q.count.get().n >= MAX_MAPS) throw new HttpError(409, "too_many", "At most " + MAX_MAPS + " maps.");
      const before = told(row);
      const after = {
        sums: body.sums === undefined ? (before ? before.sums : []) : [...new Set(body.sums.map((x) => x.toLowerCase()))],
        note: body.note === undefined ? (before ? before.note : null) : cleanText(body.note || "", 120) || null,
      };
      const changed = JSON.stringify(before) !== JSON.stringify(after);
      if (changed) {
        q.put.run(map, after.sums.join(" "), after.note, rc.account.id, now());
        log(rc, row ? "change" : "add", map, before, after);
      }
      out = { ok: true, changed, added: !row, entry: entry(q.get.get(map)) };
    });
    rc.json(200, out);
  }));

  router.delete("/api/presence/arp/maps/:map", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const map = nameOf(rc);
    tx(() => {
      const row = q.get.get(map);
      if (!row) throw new HttpError(404, "not_found", map + " is on neither list.");
      if (cleanMap(body.map) !== map) throw new HttpError(400, "confirm", "Type the map's name to take it off the list.");
      q.del.run(map);
      log(rc, "remove", map, told(row), null);
    });
    rc.json(200, { ok: true });
  }));

  return { from, listed: (map) => !closed(cleanMap(map)) };
}
