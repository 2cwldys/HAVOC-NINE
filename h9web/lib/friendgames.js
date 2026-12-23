// Browser players in a game on a player's own PC (docs/P2P_HOSTING.txt): by an invite code or with their group, never from a list.
//
// The web client's relay (relay.js) sends to the servers of servers.json and nowhere else, and this does not change it. A friend's
// game has a WebSocket of its own, <relay.path>?friend=1, which is bound to one flow of the P2P relay (p2p/lib/service.js, webJoin)
// for its whole life. What the page sends on it goes to that flow by a function call in this process: no address is ever used to
// send, so none can be smuggled in. The frames are relay.js's (4 bytes of address, 2 of port, the datagram) and the address must be
// the made-up one of that game, or the datagram is dropped.
//
// A ticket leads there. mint() makes one when an invite code was spent or the group's rule said yes (modules/p2p, arpfollow.js):
// 32 random bytes, of which only the SHA-256 is kept, in memory, with the account, its login session and the host's session. It is
// good for TICKET_SECONDS and once: it is taken off the table before it is looked at. The page sends it as the first message, as
// text; nothing is passed before, and a socket that has said nothing in FIRST_SECONDS is closed. It is in no URL, log or answer.
//
// What the ticket stands for is a pass of the P2P relay (service.js, webPass): the host's "revoke" takes it back, and then the ticket
// opens nothing.
//
// It ends when the host's game ends it (kick, ban, no more browser players, its session), the account is suspended, deleted or signed
// out, the switch is turned off, the page is silent for the relay's idle time, or it floods. Account, session and switch are looked
// at again every RECHECK_SECONDS besides the events.
//
// Players only: a host's game is a stranger's, and it runs in the page that holds this site's login. A moderator's or an admin's
// account gets no ticket and no socket (staff), and loses both when it becomes one.
//
// The switch: the site part "friendgames" (siteflags.js; admin panel or POST /api/admin/site), OFF until an admin turns it on.

import crypto from "node:crypto";
import { checkUpgrade, refuseUpgrade, acceptUpgrade, WebSocketConnection } from "./websocket.js";
import { RateLimiter, ipKey } from "./ratelimit.js";
import { clientIp } from "./http.js";
import { parseAddress } from "./servers.js";

export const FRIEND_PART = "friendgames";
export const TICKET_SECONDS = 30;
export const FIRST_SECONDS = 5;
export const RECHECK_SECONDS = 60;
const TICKET = /^[A-Za-z0-9_-]{43}$/;
const TICKETS_MAX = 1000;
const SOCKETS_MAX = 200;

// the page shows its own words for each code; none says more than this
export const FRIEND_CLOSE = {
  NO_TICKET: [4440, "no ticket"], AWAY: [4441, "the game is gone"], KICKED: [4442, "removed by the host"], NO_BROWSERS: [4443, "no browser players"],
  FULL: [4444, "full"], AGAIN: [4445, "opened again"], OFF: [4446, "switched off"], DAY: [4447, "no traffic left today"],
  STAFF: [4448, "not with a staff account"], BANNED: [4449, "banned by the host"], LEFT: [4450, "out of the game"], IDLE: [4408, "idle"], FLOOD: [4429, "too much traffic"],
  SIGNED_OUT: [4401, "signed out"], SUSPENDED: [4403, "account suspended"], TEXT: [1003, "binary messages only"], MALFORMED: [1007, "message under 6 bytes"],
  SHUTDOWN: [1001, "restarting"],
};
// why the flow ended (service.js) -> what the page is told
const WHY = {
  "no-pass": "NO_TICKET",
  kicked: "KICKED", banned: "BANNED", left: "LEFT", "day-cap": "DAY", "no-browsers": "NO_BROWSERS", full: "FULL", again: "AGAIN", idle: "IDLE", shutdown: "SHUTDOWN",
};

export function createFriendGames({ config, auth, siteFlags, events, log, now = Date.now, limits = {} }) {
  const rc = config.relay;
  const tickets = new Map(); // SHA-256 of a ticket, hex -> { hash, accountId, name, tokenHash, pass, label, until }
  const sockets = new Set();
  const tries = new RateLimiter({ max: 6, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 600, ...limits.tries, now });
  const upgrades = new RateLimiter({ max: 20, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 600, ...limits.upgrades, now });
  let provider = null; // the p2p module's { webRedeem, webOf, webJoin, webGone, webHas, webBack, barred, pardon }; null without a relay

  const isOpen = () => !!provider && siteFlags.isOpen(FRIEND_PART) && siteFlags.isOpen("webclient");
  const staff = (account) => account.role !== "user"; // anything but a plain player, an unknown role too
  const digest = (text) => crypto.createHash("sha256").update(text).digest();

  // Tries to come in, codes and groups alike: 0, or the seconds to wait
  function tooMany(accountId) {
    const lim = tries.hit(String(accountId));
    return lim.ok ? 0 : Math.max(1, lim.retryAfter);
  }

  // A ticket for that account and login, for what the relay's pass is good for. A new one ends the account's older ones
  function mint({ account, tokenHash, pass, label = "" }) {
    if (!isOpen() || staff(account)) return null;
    for (const [k, t] of tickets) if (t.accountId === account.id || t.until <= now()) tickets.delete(k);
    if (tickets.size >= TICKETS_MAX) return null;
    const text = crypto.randomBytes(32).toString("base64url");
    const hash = digest(text);
    tickets.set(hash.toString("hex"), { hash, accountId: account.id, name: account.username, tokenHash, pass, label, until: now() + TICKET_SECONDS * 1000 });
    return { ticket: text, seconds: TICKET_SECONDS };
  }

  // The ticket, taken off the table first: used, whatever comes of it. null: none, too late, or not this account's and login's
  function spend(text, accountId, tokenHash) {
    if (!TICKET.test(text)) return null;
    const hash = digest(text);
    const key = hash.toString("hex");
    const t = tickets.get(key);
    if (!t) return null;
    tickets.delete(key);
    return crypto.timingSafeEqual(hash, t.hash) && t.until > now() && t.accountId === accountId && t.tokenHash === tokenHash ? t : null;
  }

  function handleUpgrade(req, socket, head) {
    const ip = clientIp(req, config.trustProxy);
    if (!rc.enabled || !isOpen()) return refuseUpgrade(socket, 404);
    const v = checkUpgrade(req);
    if (!v.ok) return refuseUpgrade(socket, v.status, v.headers);
    const lim = upgrades.hit(ipKey(ip));
    if (!lim.ok) return refuseUpgrade(socket, 429, { "Retry-After": lim.retryAfter });
    if (!auth.checkWebSocketOrigin(req)) return refuseUpgrade(socket, 403);
    const s = auth.sessionFromRequest(req);
    if (!s || s.banned) return refuseUpgrade(socket, 401);
    if (staff(s.account)) return refuseUpgrade(socket, 403);
    let mine = 0;
    for (const r of sockets) if (r.accountId === s.account.id) mine++;
    if (sockets.size >= SOCKETS_MAX || mine >= 3) return refuseUpgrade(socket, 429, { "Retry-After": 10 });
    acceptUpgrade(socket, v.key);
    const ws = new WebSocketConnection(socket, head, { maxMessage: 6 + rc.maxDatagram, maxPendingBytes: rc.maxPendingBytes });
    const r = {
      ws, accountId: s.account.id, name: s.account.username, tokenHash: s.session.token_hash, flow: null, bytes: null,
      openedAt: now(), lastFromPage: now(), lastPing: now(), passed: 0, dropped: 0, floodSeconds: 0, closed: false, first: null,
    };
    sockets.add(r);
    r.first = setTimeout(() => { if (!r.flow) shut(r, "NO_TICKET"); }, FIRST_SECONDS * 1000);
    ws.on("message", (data, binary) => (r.flow ? fromPage(r, data, binary) : enter(r, data, binary)));
    ws.on("close", () => cleanup(r));
  }

  // The first message: the ticket, as text
  function enter(r, data, binary) {
    if (r.closed) return;
    clearTimeout(r.first);
    const t = binary || data.length > 64 ? null : spend(data.toString("latin1"), r.accountId, r.tokenHash);
    if (!t || !isOpen()) return shut(r, "NO_TICKET");
    const flow = provider.webJoin(t.pass, { account: { id: t.accountId, name: t.name }, label: t.label || t.name }, {
      data: (payload) => {
        if (r.closed || !r.bytes) return;
        if (!r.ws.send(Buffer.concat([r.bytes, payload]))) r.dropped++;
      },
      closed: (reason) => {
        if (!r.flow) return; // this side ended it, and has said why
        r.flow = null;
        shut(r, WHY[reason] || "AWAY");
      },
    });
    if (flow.error) return shut(r, WHY[flow.error] || "AWAY");
    const a = parseAddress(flow.address);
    r.bytes = Buffer.concat([a.bytes, Buffer.from([a.port >> 8, a.port & 255])]);
    r.flow = flow;
    log.info("friend.in", { user: r.name, flow: flow.flow });
    r.ws.send(r.bytes); // six bytes and no datagram: the way is open, and this is the game's address
  }

  function fromPage(r, data, binary) {
    if (r.closed) return;
    if (!binary) return shut(r, "TEXT");
    if (data.length < 6) return shut(r, "MALFORMED");
    r.lastFromPage = now();
    // the made-up address of this game, or it is dropped: it is compared, never used
    if (data.compare(r.bytes, 0, 6, 0, 6) !== 0 || !r.flow.send(data.subarray(6))) r.dropped++;
    else r.passed++;
  }

  function shut(r, what) {
    if (r.closed) return;
    const [code, reason] = FRIEND_CLOSE[what];
    const flow = r.flow;
    r.flow = null;
    if (flow) flow.close();
    r.ws.close(code, reason);
  }

  function cleanup(r) {
    if (r.closed) return;
    r.closed = true;
    clearTimeout(r.first);
    sockets.delete(r);
    const flow = r.flow;
    r.flow = null;
    if (flow) flow.close();
    log.info("friend.out", { user: r.name, seconds: Math.round((now() - r.openedAt) / 1000) });
  }

  // Account, login and switch, again
  function recheck(filter) {
    const open = isOpen();
    if (!open) tickets.clear();
    for (const r of [...sockets]) {
      if (filter && !filter(r)) continue;
      const s = auth.sessionByHash(r.tokenHash);
      if (!s) shut(r, "SIGNED_OUT");
      else if (s.banned) shut(r, "SUSPENDED");
      else if (staff(s.account)) shut(r, "STAFF");
      else if (!open) shut(r, "OFF");
    }
  }

  function dropTickets(match) {
    for (const [k, t] of tickets) if (match(t)) tickets.delete(k);
  }

  let nextCheck = now() + RECHECK_SECONDS * 1000;
  const tick = setInterval(() => {
    const t = now();
    dropTickets((x) => x.until <= t);
    if (t >= nextCheck || !isOpen()) {
      nextCheck = t + RECHECK_SECONDS * 1000;
      recheck();
    }
    for (const r of [...sockets]) {
      r.floodSeconds = r.dropped > r.passed ? r.floodSeconds + 1 : 0;
      r.passed = r.dropped = 0;
      if (r.floodSeconds >= rc.abuseCloseSeconds) {
        log.warn("friend.flood", { user: r.name });
        shut(r, "FLOOD");
      } else if (t - r.ws.lastSeen > rc.pingSeconds * 2500) r.ws.terminate();
      else if (t - r.lastPing >= rc.pingSeconds * 1000) {
        r.ws.ping();
        r.lastPing = t;
      }
    }
    tries.sweep();
    upgrades.sweep();
  }, 1000);
  tick.unref();

  const gone = (accountId) => {
    dropTickets((t) => t.accountId === accountId);
    recheck((r) => r.accountId === accountId);
  };
  const listeners = {
    "session-ended": ({ tokenHash }) => { dropTickets((t) => t.tokenHash === tokenHash); recheck((r) => r.tokenHash === tokenHash); },
    "account-sessions-ended": ({ accountId }) => gone(accountId),
    "account-banned": ({ id }) => gone(id),
    "account-role": ({ id }) => gone(id),
    "account-deleted": ({ id }) => setImmediate(() => gone(id)),
  };
  for (const [name, fn] of Object.entries(listeners)) events.on(name, fn);

  async function stop() {
    clearInterval(tick);
    for (const [name, fn] of Object.entries(listeners)) events.off(name, fn);
    tickets.clear();
    for (const r of [...sockets]) shut(r, "SHUTDOWN");
    const until = Date.now() + 500;
    while (sockets.size && Date.now() < until) await new Promise((resolve) => setTimeout(resolve, 25));
    for (const r of [...sockets]) r.ws.terminate();
  }

  return {
    set: (p) => { provider = p; if (!p) { tickets.clear(); for (const r of [...sockets]) shut(r, "AWAY"); } },
    isOpen, staff, tooMany, mint, handleUpgrade, stop,
    redeem: (o) => (provider ? provider.webRedeem(o) : Promise.resolve({ ok: false, error: "invalid" })),
    gameOf: (server, accountId) => (provider ? provider.webOf(server, accountId) : { ok: false, error: "away" }),
    // the guest of that flow is out of the host's game, how: { why: left, kick or ban, minutes }. Their way in ends, and with a kick or
    // a ban what they still hold for that host; a ticket to somebody else's game is not that host's to end. Whose flow it was, or null
    gone: (server, flow, how) => (isOpen() ? provider.webGone(server, flow, how).account : null),
    has: (server, accountId) => !!provider && provider.webHas(server, accountId),
    back: (server, accountId) => !!provider && provider.webBack(server, accountId),
    barred: (server, accountId) => (provider ? provider.barred(server, accountId) : ""),
    pardon: (host, guest) => { if (provider) provider.pardon(host, guest); },
    _spend: spend, // for the tests
    stats: () => ({ tickets: tickets.size, sockets: sockets.size }),
  };
}
