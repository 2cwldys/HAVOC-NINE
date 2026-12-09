// arpbars.js -- who may not serve in a global faction: accounts barred from the Republic, the Insurrection, or both, on every
// central server (arp.js). A bar is of the account, so it counts for each of its characters. docs\ARP_CENTRAL.txt, "Faction
// bars", is the guide.
//
// For H9's site admins (the site, tools\central_debug):
//   GET    /api/presence/arp/bars                     { bars: [entry] }
//   PUT    /api/presence/arp/bars/:username/:side     { reason?, until? }   bars an account, or changes its bar
//   DELETE /api/presence/arp/bars/:username/:side     { username }          the name typed again
// An entry is { username, side, reason, until, on, by, at }. side: republic or insurrection. until: an ISO time, or null for
// good. on: the bar is in force; one whose time is over stays on the list until it is removed. A change leaves what the body
// does not name as it was; a new bar needs a reason, which the player is told.
// Each change is one transaction with its line in arp_log ("admin_edit": by, what, username, side, before, after; the line is
// the account's) and is in the audit log.
//
// For the servers: claim and every renew have bars: [[member, side, reason, until]], side 1 the Republic and 2 the
// Insurrection, until as the player reads it or "". A renew names all bars in force of the characters the server holds, so a
// change counts with the next one, within a minute. What ARP_H9Central does with them is in its own text.

import { cleanText } from "./modes.js";

const SIDES = { republic: 1, insurrection: 2 };
const WORDS = ["", "republic", "insurrection"];
const MAX_REASON = 100; // bytes: the plugin's chat line has room for that
const MAX_TIME = 4102444800; // the year 2100

export function createArpBars({ db, router, tx, HttpError, accounts, now, iso, record, siteAdmin, audit }) {
  const COLUMNS = "SELECT x.*, a.username, b.username AS by_name FROM arp_bars x JOIN accounts a ON a.id = x.account_id LEFT JOIN accounts b ON b.id = x.by_id ";
  const q = {
    get: db.prepare(COLUMNS + "WHERE x.account_id = ? AND x.side = ?"),
    all: db.prepare(COLUMNS + "ORDER BY a.username_key, x.side"),
    live: db.prepare("SELECT side, reason, until FROM arp_bars WHERE account_id = ? AND (until IS NULL OR until > ?) ORDER BY side"),
    put: db.prepare(`INSERT INTO arp_bars (account_id, side, reason, until, by_id, at) VALUES (?, ?, ?, ?, ?, ?)
      ON CONFLICT (account_id, side) DO UPDATE SET reason = excluded.reason, until = excluded.until, by_id = excluded.by_id, at = excluded.at`),
    del: db.prepare("DELETE FROM arp_bars WHERE account_id = ? AND side = ?"),
  };

  // the bars in force of these characters ({ id, account_id }), for their server
  const of = (characters, t) => characters.flatMap((ch) => q.live.all(ch.account_id, t)
    .map((r) => ["c" + ch.id, r.side, r.reason, r.until === null ? "" : iso(r.until).slice(0, 16).replace("T", " ") + " UTC"]));

  const told = (row) => (row ? { reason: row.reason, until: row.until === null ? null : iso(row.until) } : null);
  const entry = (row) => ({ username: row.username, side: WORDS[row.side], ...told(row), on: row.until === null || row.until > now(), by: row.by_name || null, at: iso(row.at) });

  function target(rc) {
    const account = accounts.getByUsername(rc.params.username);
    if (!account) throw new HttpError(404, "not_found", "No such account.");
    const word = String(rc.params.side).toLowerCase();
    if (!Object.hasOwn(SIDES, word)) throw new HttpError(400, "bad_side", "side: republic or insurrection.");
    return { account, word, side: SIDES[word] };
  }

  function log(rc, what, { account, word }, before, after) {
    record(account, null, null, "admin_edit", { by: rc.account.username, what: "bar " + what, username: account.username, side: word, before, after });
    if (audit) audit.record({ actor: rc.account, action: "arp.bar." + what, target: account, subject: "central ARP", detail: JSON.stringify({ side: word, before, after }) });
  }

  router.get("/api/presence/arp/bars", siteAdmin(async (req, res, rc) => {
    rc.json(200, { ok: true, bars: q.all.all().map(entry) });
  }));

  router.put("/api/presence/arp/bars/:username/:side", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const who = target(rc);
    let reason;
    if (body.reason !== undefined) {
      reason = cleanText(body.reason, 1000);
      if (!reason || Buffer.byteLength(reason) > MAX_REASON) throw new HttpError(400, "bad_reason", "reason: a text of at most " + MAX_REASON + " characters. The player is told it.");
    }
    let until;
    if (body.until === null) until = null;
    else if (body.until !== undefined) {
      until = typeof body.until === "string" ? Math.floor(Date.parse(body.until) / 1000) : NaN;
      if (!Number.isSafeInteger(until) || until > MAX_TIME) throw new HttpError(400, "bad_until", "until: an ISO time, or null for good.");
    }
    let out;
    tx(() => {
      const row = q.get.get(who.account.id, who.side);
      if (!row && reason === undefined) throw new HttpError(400, "bad_reason", "A bar needs a reason. The player is told it.");
      const next = { reason: reason === undefined ? row.reason : reason, until: until === undefined ? (row ? row.until : null) : until };
      const changed = !row || next.reason !== row.reason || next.until !== row.until;
      if (changed) {
        if (next.until !== null && next.until <= now()) throw new HttpError(400, "bad_until", "until: that time is over.");
        q.put.run(who.account.id, who.side, next.reason, next.until, rc.account.id, now());
        log(rc, row ? "change" : "add", who, told(row), told(next));
      }
      out = { ok: true, changed, added: !row, entry: entry(q.get.get(who.account.id, who.side)) };
    });
    rc.json(200, out);
  }));

  router.delete("/api/presence/arp/bars/:username/:side", siteAdmin(async (req, res, rc) => {
    const body = await rc.body();
    const who = target(rc);
    tx(() => {
      const row = q.get.get(who.account.id, who.side);
      if (!row) throw new HttpError(404, "not_found", who.account.username + " isn't barred from that side.");
      if (String(body.username || "").trim().toLowerCase() !== who.account.username.toLowerCase()) throw new HttpError(400, "confirm", "Type the account's name to remove its bar.");
      q.del.run(who.account.id, who.side);
      log(rc, "remove", who, told(row), null);
    });
    rc.json(200, { ok: true });
  }));

  return { of };
}
