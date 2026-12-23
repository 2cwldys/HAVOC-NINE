// The way of a linked game into the mods pages (docs/MODS_BRIDGE.txt, section 1). The game, with its link token as a Bearer, asks for a
// ticket; it opens its window with the ticket in a POST body; that window gets a cookie which is good for /api/mods/ and nothing else on
// the site, and never carries more than a member's rights. Tickets and visits live in memory, by their SHA-256: a restart ends them, and
// so does the end of the link, of the account's sign-ins or of the account.

import crypto from "node:crypto";
import { parseCookies, serializeCookie } from "../../lib/http.js";

export const COOKIE = "__Host-h9_mods";
const TICKET_SECONDS = 60, VISIT_SECONDS = 12 * 3600, MAX = 20000;
const TOKEN = /^[A-Za-z0-9_-]{43}$/;
const hash = (t) => crypto.createHash("sha256").update(t).digest("hex");

export function createVisits({ accounts, events, now }) {
  const tickets = new Map(), visits = new Map(); // hash -> { id, until }
  const make = (map, id, seconds) => {
    const t = now();
    if (map.size >= MAX) for (const [k, v] of map) if (v.until <= t || map.size >= MAX) map.delete(k);
    const token = crypto.randomBytes(32).toString("base64url");
    map.set(hash(token), { id, until: t + seconds });
    return token;
  };
  const drop = (id) => { for (const map of [tickets, visits]) for (const [k, v] of map) if (v.id === id) map.delete(k); };
  const account = (v) => {
    const a = v && v.until > now() ? accounts.getById(v.id) : null;
    return a && !accounts.isBanned(a, now()) ? a : null;
  };
  const listeners = {
    "account-unlink": (e) => drop(e.id), "account-deleted": (e) => drop(e.id), "account-banned": (e) => drop(e.id), "account-sessions-ended": (e) => drop(e.accountId),
  };
  for (const [name, fn] of Object.entries(listeners)) events.on(name, fn);
  return {
    ticket: (id) => ({ ticket: make(tickets, id, TICKET_SECONDS), expiresIn: TICKET_SECONDS }),
    /** The Set-Cookie value for a good ticket, or null. A ticket is spent by the first try. */
    enter(ticket) {
      if (typeof ticket !== "string" || !TOKEN.test(ticket)) return null;
      const k = hash(ticket), t = tickets.get(k);
      tickets.delete(k);
      const a = account(t);
      return a ? serializeCookie(COOKIE, make(visits, a.id, VISIT_SECONDS), { maxAge: VISIT_SECONDS }) : null;
    },
    /** The account whose game opened this window, or null. */
    of(req) {
      const token = parseCookies(req.headers.cookie).get(COOKIE);
      return token && TOKEN.test(token) ? account(visits.get(hash(token))) : null;
    },
    stop() { for (const [name, fn] of Object.entries(listeners)) events.off(name, fn); },
  };
}
