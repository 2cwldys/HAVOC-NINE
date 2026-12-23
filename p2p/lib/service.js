// h9rv: the rendezvous and relay service of the P2P join path. One object, two faces:
//   * a JSON control plane (handleHttp, mounted on any node:http server or h9web's router): hosts open a session and mint
//     invites, joiners redeem an invite, hosts long-poll for their joiners; a host may list its session publicly, and anybody
//     may then ask the public list for a one-use, relay-only guest invite;
//   * for the site that runs the service (openServer, joinServer): a session for a game server the site knows, and a
//     player the site lets in gets a flow to that server at once, with no code;
//   * for the site's web client (webRedeem, webOf, webJoin, webGone): a browser player's end of a flow is a pair of function calls inside
//     this program, never an address: what the browser sends goes to the host's end of that flow and nowhere else;
//   * ONE UDP port, the data plane: every packet is authenticated (lib/wire.js), nothing is answered unless it verifies, and
//     a datagram is only ever passed between the two sides of one flow.
// The calls, the limits and the threat model are in p2p/README.txt and docs/P2P_HOSTING.txt.
//
// The state lives in memory only. A restart forgets every session, invite and flow; the hosts open again by themselves.
// Nothing secret is written anywhere; no address is logged (an 8-hex-digit keyed tag stands for it).
//
// Fails closed: a request that does not verify, a packet that does not verify, a limit that is hit, a switch that is off: the
// answer is no (HTTP) or silence (UDP). With config.enabled false nothing listens at all.

import crypto from "node:crypto";
import dgram from "node:dgram";
import {
  T, F_HOST, MIN_HELLO, ReplayWindow, decodeHeader, payloadOf, verify, encode, hostFlowKey,
  ackPayload, peerPayload, publicUnicast, MAX_PAYLOAD,
} from "./wire.js";
import { RateLimiter, TokenBucket } from "./limits.js";
import { newCode, formatCode, normaliseCode, codeHash, randomKey, randomId32, randomToken, b64, unb64, loopbackAlias, addressTag } from "./codes.js";

export const DEFAULTS = Object.freeze({
  enabled: true,
  // where the clients are told to send UDP (the VPS's public name or address)
  publicUdp: { host: "127.0.0.1", port: 27248 },
  bind: { http: { host: "127.0.0.1", port: 28247 }, udp: { host: "0.0.0.0", port: 27248 } },
  // service-wide switches, each with its own off: no endpoint is ever handed to a peer / no datagram is ever relayed
  direct: { enabled: true },
  relay: { enabled: true },
  // the public list: a host may list its session (an auth entry with public false may not); enabled false keeps nothing and answers 404 / 403
  listing: { enabled: true, ttlSeconds: 45, inviteSeconds: 600 },
  // reserved, not implemented: createService refuses to start while either key is set
  publicPorts: { range: "", max: 0 },
  allowPrivatePeers: false,
  trustProxyHeader: "", // e.g. "x-real-ip" behind nginx; empty uses the socket address
  limits: {
    sessionsTotal: 200, sessionsPerAccount: 2, flowsPerSession: 16, flowsTotal: 2000, invitesPerSession: 16,
    inviteTtlMax: 900, inviteTtlDefault: 600, usesMax: 8,
    sessionIdleSeconds: 90, flowIdleSeconds: 90, flowMaxSeconds: 8 * 3600, sessionMaxSeconds: 12 * 3600,
    maxBody: 4096, pollMaxSeconds: 25,
    openPerAccount: { max: 6, windowSeconds: 3600, blockSeconds: 60, maxBlockSeconds: 3600 },
    invitePerSession: { max: 30, windowSeconds: 3600, blockSeconds: 60, maxBlockSeconds: 3600 },
    redeemPerIp: { max: 10, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 3600 },
    redeemFailPerIp: { max: 5, windowSeconds: 60, blockSeconds: 60, maxBlockSeconds: 21600 },
    redeemFailGlobalPerMinute: 120,
    flowPps: 800, flowPpsBurst: 1600, flowBps: 192000, flowBpsBurst: 384000,
    unlatchedPps: 50, unlatchedBurst: 100,
    verifyPerSecond: 40000, verifyBurst: 80000,
    relayBytesPerAccountPerDay: 4 * 1024 * 1024 * 1024,
    // browser players in a host's game: how many, what one may send and be sent, and all of a host's together (their own budgets:
    // they take nothing from a desktop player's flow); the part of the host's day they may use
    webFlowsPerSession: 4, webIdleSeconds: 60, webFlowPps: 300, webFlowPpsBurst: 600, webFlowBps: 128000, webFlowBpsBurst: 256000,
    webHostPps: 900, webHostPpsBurst: 1800, webHostBps: 384000, webHostBpsBurst: 768000, webDayShare: 0.25,
    // of that part, one guest's; how long who lost the line may come back without a new invite, and how long who was kicked may not
    webGuestShare: 0.25, webBackSeconds: 300, kickSeconds: 300, bansPerHost: 500,
    listingPerSession: { max: 10, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 600 },
    publicListPerIp: { max: 30, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 600 },
    publicJoinPerIp: { max: 6, windowSeconds: 60, blockSeconds: 60, maxBlockSeconds: 3600 },
    publicJoinPerAccount: { max: 20, windowSeconds: 3600, blockSeconds: 60, maxBlockSeconds: 3600 },
    publicJoinPerSession: { max: 30, windowSeconds: 3600, blockSeconds: 60, maxBlockSeconds: 3600 },
    publicFailPerIp: { max: 10, windowSeconds: 60, blockSeconds: 60, maxBlockSeconds: 21600 },
    publicJoinGlobalPerMinute: 120,
    listedMax: 100, publicInvitesPerSession: 4, publicFlowsPerSession: 8, publicListCacheSeconds: 5,
  },
  // development authentication: bearer tokens -> accounts. A production deployment passes its own `auth` object.
  dev: { hosts: {}, accounts: {} },
});

function merge(base, over) {
  const out = Array.isArray(base) ? base.slice() : { ...base };
  for (const [k, v] of Object.entries(over || {})) {
    out[k] = v && typeof v === "object" && !Array.isArray(v) && base[k] && typeof base[k] === "object" ? merge(base[k], v) : v;
  }
  return out;
}

export function ipKey(ip) {
  const text = String(ip || "");
  if (!text.includes(":")) return text;
  const parts = text.split("::");
  const head = parts[0] ? parts[0].split(":") : [];
  const tail = parts.length > 1 && parts[1] ? parts[1].split(":") : [];
  const full = head.concat(new Array(Math.max(0, 8 - head.length - tail.length)).fill("0"), tail);
  return full.slice(0, 4).map((h) => (h || "0").toLowerCase().replace(/^0+(?=.)/, "")).join(":") + "::/64";
}

// a long packet of the engine's own relay code goes as parts (net_h9p2p.c): -9, its id (2), the part (1), how many (1), the bytes
const PART = 1400, PARTS = 48, PART_MARK = Buffer.from([0xf7, 0xff, 0xff, 0xff]);
const WEB_PACKET = 4096; // the longest packet a browser's game sends
const RECENT_MAX = 256; // ended flows a session remembers
const WHYS = new Set(["left", "kick", "ban"]);
const LOST = new Set(["left", "idle", "joiner-left"]); // a browser player's flow that ended so: they may come back for a while

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// auth: { host(token) -> { id, name, public? } | null, account(token) -> { id, name } | null (both may be async), accountsAvailable }.
//   public false forbids listing for that host; accountsAvailable false refuses requireAccount invites and listings (it is
//   true unless an auth object says otherwise; the development auth says it only when dev.accounts has an entry).
// clientAddress(req): the visitor's address, for the per-address limits; clientAccount(req): the signed-in visitor's
//   { id, name } or null. bans: { load() -> [[host account, guest account, until ms or 0 for ever, guest's name], ...], save(list) }: where the bans of
//   hosts are kept while this program is not running; without it they end with it. h9web passes all three; a standalone service uses the socket's address and the body's account token.
export function createService({ config: userConfig = {}, auth: userAuth = null, log = () => {}, now = Date.now, clientAddress: userClientAddress = null, clientAccount: userClientAccount = null, bans: banStore = null } = {}) {
  const cfg = merge(DEFAULTS, userConfig);
  if (cfg.publicPorts && (cfg.publicPorts.range || cfg.publicPorts.max)) throw new Error("publicPorts is not implemented yet: leave publicPorts.range empty and publicPorts.max 0");
  const L = cfg.limits;
  const logTagSecret = crypto.randomBytes(16);
  const tag = (ip) => addressTag(logTagSecret, ip);

  const auth = userAuth || {
    host: (token) => cfg.dev.hosts[token] || null,
    account: (token) => cfg.dev.accounts[token] || null,
    accountsAvailable: Object.keys(cfg.dev.accounts).length > 0,
  };
  const accountsAvailable = () => auth.accountsAvailable !== false;

  const sessions = new Map(); // id -> session
  const sessionsByCtl = new Map(); // ctl flow id -> session
  const invites = new Map(); // code hash -> invite
  const flows = new Map(); // flow id -> flow
  const perAccountSessions = new Map(); // account id -> count
  const dailyRelay = new Map(); // account id -> { day, bytes }
  const webDaily = new Map(); // account id -> { day, bytes }: the part of it that browser players used
  const webGuestDaily = new Map(); // "host account:guest account" -> { day, bytes }
  const passes = new Map(); // a browser player's permission to come in once (webPass) -> { session, accountId, invite, hash, until }
  const bars = new Map(); // host account -> Map(guest account -> { until, ban }): who stays out
  const byServer = new Map(); // "a.b.c.d:port" -> the session that carries that server
  const aliases = new Map(); // the address a server has for those who join it here -> session
  const publicById = new Map(); // public id -> session (a session that has been listed; the id is not the session's secret one)
  let publicCache = null; // { at, text }: GET /v1/public is computed at most once per publicListCacheSeconds
  const stats = {
    http: 0, redeemOk: 0, redeemFail: 0, opened: 0, invitesMade: 0, rx: 0, tx: 0, relayed: 0, relayedBytes: 0, punchInfo: 0,
    listings: 0, publicJoins: 0, publicRefused: 0,
    drops: Object.create(null),
  };
  const drop = (why) => { stats.drops[why] = (stats.drops[why] || 0) + 1; };

  const limitOpen = new RateLimiter({ ...L.openPerAccount, now });
  const limitInvite = new RateLimiter({ ...L.invitePerSession, now });
  const limitRedeem = new RateLimiter({ ...L.redeemPerIp, now });
  const limitRedeemFail = new RateLimiter({ ...L.redeemFailPerIp, now });
  const failGlobal = new TokenBucket(L.redeemFailGlobalPerMinute / 60, L.redeemFailGlobalPerMinute, now);
  const limitListing = new RateLimiter({ ...L.listingPerSession, now });
  const limitPublicList = new RateLimiter({ ...L.publicListPerIp, now });
  const limitPublicJoinIp = new RateLimiter({ ...L.publicJoinPerIp, now });
  const limitPublicJoinAccount = new RateLimiter({ ...L.publicJoinPerAccount, now });
  const limitPublicJoinSession = new RateLimiter({ ...L.publicJoinPerSession, now });
  const limitPublicFail = new RateLimiter({ ...L.publicFailPerIp, now });
  const publicJoinGlobal = new TokenBucket(L.publicJoinGlobalPerMinute / 60, L.publicJoinGlobalPerMinute, now);
  // Every tag check costs one HMAC; this bounds what a flood of forged packets can cost, whatever addresses it comes from.
  const verifyBudget = new TokenBucket(L.verifyPerSecond, L.verifyBurst, now);

  let udp = null;
  let timer = null;
  let stopped = false;

  const udpSend = (buf, port, ip) => {
    if (!udp) return;
    stats.tx++;
    udp.send(buf, port, ip, () => {});
  };

  // ---- sessions, invites, flows ---------------------------------------------------------------------------------

  function idleOk(s) {
    return now() - s.lastSeen < L.sessionIdleSeconds * 1000;
  }

  function closeSession(s, reason) {
    if (!sessions.delete(s.id)) return;
    sessionsByCtl.delete(s.ctl);
    for (const flowId of [...s.flows]) closeFlow(flows.get(flowId), reason, false);
    for (const h of s.invites) invites.delete(h);
    dropPasses(s);
    if (s.pub) publicById.delete(s.pub);
    unbind(s);
    s.listing = null;
    perAccountSessions.set(s.accountId, Math.max(0, (perAccountSessions.get(s.accountId) || 1) - 1));
    if (s.waiter) s.waiter.resolve([{ t: "closed", reason }]);
    log("session.close", { session: s.id.slice(0, 6), reason });
  }

  function unbind(s) {
    if (s.server && byServer.get(s.server) === s) byServer.delete(s.server);
    if (s.alias) aliases.delete(s.alias);
    s.server = null;
    s.alias = null;
  }

  function closeFlow(f, reason, notifyHost = true) {
    if (!f || f.closed) return;
    f.closed = true;
    flows.delete(f.id);
    const s = f.session;
    s.flows.delete(f.id);
    if (f.public) s.publicFlows = Math.max(0, s.publicFlows - 1);
    // tell both ends (best effort), the joiner first
    if (f.jEndpoint) udpSend(encode({ type: T.CLOSE, flags: F_HOST, flow: f.id, seq: f.seqToJ++, payload: Buffer.from([reason === "kicked" ? 2 : 1]) }, f.kJ), f.jEndpoint.port, f.jEndpoint.ip);
    if (s.hostEndpoint && notifyHost) udpSend(encode({ type: T.CLOSE, flags: 0, flow: f.id, seq: f.seqToH++, payload: Buffer.from([1]) }, f.kH), s.hostEndpoint.port, s.hostEndpoint.ip);
    if (f.web) {
      const web = f.web;
      f.web = null;
      s.webFlows = Math.max(0, s.webFlows - 1);
      if (LOST.has(reason) && !f.noBack) s.webBack.set(f.account.id, { until: now() + L.webBackSeconds * 1000, invite: f.invite, hash: f.inviteHash, flow: f.id, account: f.account });
      try { web.closed(reason); } catch (e) { log("web.sink_error", { error: String(e && e.message) }); }
    }
    if (f.account) {
      s.recent.set(f.id, { account: f.account, until: now() + L.webBackSeconds * 1000 });
      if (s.recent.size > RECENT_MAX) s.recent.delete(s.recent.keys().next().value);
    }
    pushEvent(s, { t: "gone", flow: f.id, reason });
    log("flow.close", { flow: f.id, reason, rx: f.rx, tx: f.tx });
  }

  function pushEvent(s, ev) {
    if (s.events.length >= 64) s.events.shift();
    s.events.push(ev);
    if (s.waiter) {
      const w = s.waiter;
      s.waiter = null;
      w.resolve(s.events.splice(0));
    }
  }

  function addRelayBytes(accountId, n) {
    const day = Math.floor(now() / 86400000);
    let d = dailyRelay.get(accountId);
    if (!d || d.day !== day) {
      d = { day, bytes: 0 };
      dailyRelay.set(accountId, d);
    }
    d.bytes += n;
    return d.bytes <= L.relayBytesPerAccountPerDay;
  }

  function dropInvite(inv) {
    invites.delete(inv.hash);
    inv.session.invites.delete(inv.hash);
    inv.session.publicInvites.delete(inv.hash);
  }

  // A listing is live for listing.ttlSeconds after the host's last call, while its session is open and the service lists at all.
  function listingLive(s) {
    return !!(s.listing && cfg.listing.enabled && sessions.has(s.id) && idleOk(s) && now() - s.listing.updated < cfg.listing.ttlSeconds * 1000);
  }

  function listedCount() {
    let n = 0;
    for (const s of sessions.values()) if (listingLive(s)) n++;
    return n;
  }

  // Takes the session off the list and revokes its unspent public guest invites; the guests already in stay (the host kicks them).
  function unlist(s) {
    s.listing = null;
    let n = 0;
    for (const h of [...s.publicInvites]) {
      const inv = invites.get(h);
      if (inv) dropInvite(inv);
      else { s.invites.delete(h); s.publicInvites.delete(h); }
      n++;
    }
    return n;
  }

  const printable = (v, max) => String(v).replace(/[^\x20-\x7e]/g, "?").slice(0, max);
  const clampInt = (v, lo, hi) => Math.min(Math.max(Math.floor(Number(v) || 0), lo), hi);
  const blockedSeconds = (limiter, key) => {
    const e = limiter.entry(key, false);
    return e && e.blockedUntil > now() ? Math.ceil((e.blockedUntil - now()) / 1000) : 0;
  };

  // ---- HTTP ------------------------------------------------------------------------------------------------------

  // The address a control-plane request came from, for the per-address limits. h9web passes its own (the visitor behind nginx and Cloudflare).
  function defaultClientAddress(req) {
    if (cfg.trustProxyHeader) {
      const v = req.headers[cfg.trustProxyHeader];
      if (v) return String(v).split(",")[0].trim();
    }
    return req.socket.remoteAddress || "";
  }
  const clientAddress = userClientAddress || defaultClientAddress;

  function readBody(req) {
    return new Promise((resolve, reject) => {
      const chunks = [];
      let n = 0;
      let over = false;
      req.on("data", (c) => {
        n += c.length;
        if (over) return;
        if (n > L.maxBody) {
          over = true;
          chunks.length = 0;
          reject(Object.assign(new Error("body too large"), { status: 413 }));
          return;
        }
        chunks.push(c);
      });
      req.on("end", () => resolve(Buffer.concat(chunks)));
      req.on("error", reject);
    });
  }

  function reply(res, status, body, headers = {}) {
    const text = JSON.stringify(body);
    res.writeHead(status, { "Content-Type": "application/json", "Cache-Control": "no-store", "X-Content-Type-Options": "nosniff", "Content-Length": Buffer.byteLength(text), ...headers });
    res.end(text);
  }

  // The host's requests are signed: X-H9-Sig: s=<session>;t=<ms>;n=<nonce>;m=<hex HMAC-SHA256(hostKey, method LF path LF t LF n LF bodyMac)>,
  // bodyMac being hex HMAC-SHA256(hostKey, "body" LF body): the body is covered by the same key, with no plain hash of it.
  // The key itself never travels again after the open. A request outside +-60 s of the clock, or whose nonce was seen, is refused.
  function verifyHost(req, path, raw) {
    const h = String(req.headers["x-h9-sig"] || "");
    // only the four keys of the signature are read, into a Map: a key of the header is never a property name
    const parts = new Map();
    for (const part of h.split(";")) {
      const i = part.indexOf("=");
      const k = i > 0 ? part.slice(0, i).trim() : "";
      if (k === "s" || k === "t" || k === "n" || k === "m") parts.set(k, part.slice(i + 1).trim());
    }
    const f = { s: parts.get("s"), t: parts.get("t"), n: parts.get("n"), m: parts.get("m") };
    const s = sessions.get(f.s || "");
    if (!s || !f.t || !f.n || !f.m || f.n.length > 64) return null;
    const t = Number(f.t);
    if (!Number.isFinite(t) || Math.abs(now() - t) > 60000) return null;
    const bodyMac = crypto.createHmac("sha256", s.hostKey).update(Buffer.concat([Buffer.from("body\n"), raw])).digest("hex");
    const want = crypto.createHmac("sha256", s.hostKey).update(req.method + "\n" + path + "\n" + f.t + "\n" + f.n + "\n" + bodyMac).digest("hex");
    const a = Buffer.from(want);
    const b = Buffer.from(f.m);
    if (a.length !== b.length || !crypto.timingSafeEqual(a, b)) return null;
    for (const [n, exp] of s.nonces) if (exp < now()) s.nonces.delete(n);
    if (s.nonces.has(f.n) || s.nonces.size >= 512) return null;
    s.nonces.set(f.n, now() + 130000);
    s.lastSeen = now();
    return s;
  }

  function parseJson(raw) {
    if (!raw.length) return {};
    try {
      const v = JSON.parse(raw.toString("utf8"));
      return v && typeof v === "object" && !Array.isArray(v) ? v : null;
    } catch (e) {
      return null;
    }
  }

  async function handleHttp(req, res) {
    stats.http++;
    const url = new URL(req.url, "http://x");
    const path = url.pathname;
    if (!cfg.enabled) return reply(res, 503, { error: "disabled" });
    try {
      if (req.method === "GET" && path === "/v1/health") return reply(res, 200, { ok: true, v: 1, direct: cfg.direct.enabled, relay: cfg.relay.enabled, listing: cfg.listing.enabled });
      if (req.method === "GET" && path === "/v1/public") return publicList(req, res);
      if (req.method !== "POST") return reply(res, 405, { error: "method" });
      const raw = await readBody(req);
      if (path === "/v1/join/redeem") return await redeem(req, res, raw);
      if (path === "/v1/public/join") return await publicJoin(req, res, raw);
      if (path === "/v1/host/open") return await hostOpen(req, res, raw);
      const s = verifyHost(req, path, raw);
      if (!s) return reply(res, 401, { error: "unauthorized" });
      const body = parseJson(raw);
      if (!body) return reply(res, 400, { error: "bad json" });
      if (path === "/v1/host/invite") return hostInvite(res, s, body);
      if (path === "/v1/host/poll") return await hostPoll(res, s, body);
      if (path === "/v1/host/revoke") return hostRevoke(res, s, body);
      if (path === "/v1/host/listing") return hostListing(res, s, body);
      if (path === "/v1/host/web") {
        if (typeof body.allow !== "boolean") return reply(res, 400, { error: "bad request" });
        setWeb(s, body.allow);
        return reply(res, 200, { ok: true, web: s.web });
      }
      if (path === "/v1/host/unban") return hostUnban(res, s, body);
      if (path === "/v1/host/close") {
        closeSession(s, "host-closed");
        return reply(res, 200, { ok: true });
      }
      return reply(res, 404, { error: "not found" });
    } catch (e) {
      if (e && e.status === 413) {
        // answer, then drop the connection: what is still arriving is not read any further
        res.on("finish", () => req.destroy());
        return reply(res, 413, { error: "too large" }, { Connection: "close" });
      }
      log("http.error", { error: String(e && e.message) });
      return reply(res, 500, { error: "error" });
    }
  }

  function newSession(who, { name, direct, relay }) {
    const id = randomToken(16);
    const ctl = randomId32((n) => flows.has(n) || sessionsByCtl.has(n));
    const s = {
      id, ctl, hostKey: randomKey(), accountId: who.id, accountName: String(who.name || "").slice(0, 32),
      name: String(name || who.name || "game").replace(/[^\x20-\x7e]/g, "?").slice(0, 40),
      direct: direct && cfg.direct.enabled,
      relay: relay && cfg.relay.enabled,
      createdAt: now(), lastSeen: now(), hostEndpoint: null, hostWin: new ReplayWindow(), seqCtl: 1, unlatched: new TokenBucket(L.unlatchedPps, L.unlatchedBurst, now),
      flows: new Set(), invites: new Set(), events: [], waiter: null, nonces: new Map(),
      virtual: loopbackAlias(101, id),
      publicInvites: new Set(), publicFlows: 0, canList: who.public !== false, pub: null, listing: null,
      server: null, alias: null,
      // browser players: only when the host's game says so. One that says nothing is too old to show who is one
      web: false, webFlows: 0, webAddress: null, webPps: null, webBps: null,
      webBack: new Map(), // guest account -> { until, invite, hash, flow, account }: lost the line, may come back
      recent: new Map(), // flow id -> { account, until }: whose flow that was. The host's word about it can come late
    };
    sessions.set(id, s);
    sessionsByCtl.set(ctl, s);
    perAccountSessions.set(who.id, (perAccountSessions.get(who.id) || 0) + 1);
    stats.opened++;
    log("session.open", { session: id.slice(0, 6), account: who.id, direct: s.direct, relay: s.relay });
    return s;
  }

  async function hostOpen(req, res, raw) {
    const body = parseJson(raw);
    if (!body) return reply(res, 400, { error: "bad json" });
    const m = /^Bearer (.{1,200})$/.exec(String(req.headers.authorization || ""));
    const who = m ? await auth.host(m[1]) : null;
    if (!who) return reply(res, 401, { error: "unauthorized" });
    const lim = limitOpen.hit("a" + who.id);
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    if (sessions.size >= L.sessionsTotal || (perAccountSessions.get(who.id) || 0) >= L.sessionsPerAccount) return reply(res, 429, { error: "too many sessions" }, { "Retry-After": "30" });
    const s = newSession(who, { name: body.name, direct: body.directAllowed !== false, relay: body.relayAllowed !== false });
    s.web = body.web === true;
    return reply(res, 200, {
      v: 1, session: s.id, ctl: s.ctl, hostKey: b64(s.hostKey), udp: cfg.publicUdp, now: now(), virtual: s.virtual,
      direct: s.direct, relay: s.relay,
      limits: { inviteTtlMax: L.inviteTtlMax, usesMax: L.usesMax, flowsPerSession: L.flowsPerSession, sessionIdleSeconds: L.sessionIdleSeconds },
    });
  }

  function hostInvite(res, s, body) {
    const lim = limitInvite.hit(s.id);
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    if (body.requireAccount === true && !accountsAvailable()) return reply(res, 400, { error: "accounts unavailable" });
    pardon(s.accountId, null); // a new invite: whoever was kicked before it may come again
    if (s.invites.size - s.publicInvites.size >= L.invitesPerSession) return reply(res, 429, { error: "too many invites" }, { "Retry-After": "30" });
    const ttl = Math.min(Math.max(Number(body.ttl) || L.inviteTtlDefault, 10), L.inviteTtlMax);
    const uses = Math.min(Math.max(Math.floor(Number(body.uses) || 1), 1), L.usesMax);
    let code;
    let hash;
    do {
      code = newCode();
      hash = codeHash(code);
    } while (invites.has(hash));
    const inv = {
      id: randomToken(6), hash, session: s, expires: now() + ttl * 1000, usesLeft: uses,
      label: String(body.label || "").replace(/[^\x20-\x7e]/g, "?").slice(0, 32),
      requireAccount: body.requireAccount === true,
      direct: body.direct !== false, createdAt: now(),
    };
    invites.set(hash, inv);
    s.invites.add(hash);
    stats.invitesMade++;
    log("invite.make", { session: s.id.slice(0, 6), invite: inv.id, ttl, uses });
    return reply(res, 200, { code: formatCode(code), id: inv.id, expires: inv.expires, ttl, uses });
  }

  async function hostPoll(res, s, body) {
    if (s.events.length) return reply(res, 200, { events: s.events.splice(0), now: now() });
    const wait = Math.min(Math.max(Number(body.wait) || 20, 1), L.pollMaxSeconds) * 1000;
    if (s.waiter) s.waiter.resolve([]);
    const events = await new Promise((resolve) => {
      const t = setTimeout(() => {
        if (s.waiter && s.waiter.resolve === done) s.waiter = null;
        resolve([]);
      }, wait);
      const done = (ev) => {
        clearTimeout(t);
        resolve(ev);
      };
      s.waiter = { resolve: done };
    });
    s.lastSeen = now();
    return reply(res, 200, { events, now: now() });
  }

  function hostRevoke(res, s, body) {
    let n = 0;
    if (body.all === true) {
      for (const h of [...s.invites]) {
        const inv = invites.get(h);
        if (inv) dropInvite(inv);
        else s.invites.delete(h);
        n++;
      }
      n += dropPasses(s);
      s.webBack.clear();
      for (const id of [...s.flows]) { closeFlow(flows.get(id), "kicked"); n++; }
    } else if (typeof body.invite === "string") {
      for (const h of [...s.invites]) {
        const inv = invites.get(h);
        if (inv && inv.id === body.invite) { dropInvite(inv); n++; }
      }
      n += dropPasses(s, (p) => p.invite === body.invite);
      for (const [who, b] of s.webBack) if (b.invite === body.invite) s.webBack.delete(who);
      // who is in on it plays on, but it is no way back for them any more
      for (const id of s.flows) { const f = flows.get(id); if (f && f.web && f.invite === body.invite) f.noBack = true; }
    } else if (Number.isInteger(body.flow)) {
      // why: left (out of the game by themselves, or the line is gone), kick (also when nothing is said) or ban with its minutes
      const why = WHYS.has(body.why) ? body.why : "kick";
      const f = flows.get(body.flow), live = !!f && f.session === s;
      // a player can be quicker than the host's word: gone, and in again on another flow. A kick or a ban is about the player
      const account = live ? f.account : body.why === undefined ? null : recentAccount(s, (id) => id === body.flow);
      if (account && why !== "left") n = putOut(s, account, why, body.minutes) || 1;
      else if (live) {
        closeFlow(f, why === "left" ? "left" : "kicked");
        n++;
      }
    }
    return reply(res, 200, { ok: true, revoked: n });
  }

  // POST /v1/host/listing: the host lists its session (public true, repeated within listing.ttlSeconds) or takes it off the list at once.
  function hostListing(res, s, body) {
    const lim = limitListing.hit(s.id);
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    if (typeof body.public !== "boolean") return reply(res, 400, { error: "bad listing" });
    if (body.public === false) return reply(res, 200, { ok: true, ttl: 0, revoked: unlist(s) });
    if (!cfg.listing.enabled || !s.canList) return reply(res, 403, { error: "listing disabled" });
    const types = { name: "string", map: "string", players: "number", max: "number", password: "boolean", requireAccount: "boolean", directPublic: "boolean" };
    for (const [k, type] of Object.entries(types)) if (body[k] !== undefined && typeof body[k] !== type) return reply(res, 400, { error: "bad listing" });
    if (!s.relay || !cfg.relay.enabled) return reply(res, 400, { error: "relay off" });
    if (body.requireAccount === true && !accountsAvailable()) return reply(res, 400, { error: "accounts unavailable" });
    if (!listingLive(s) && listedCount() >= L.listedMax) return reply(res, 429, { error: "list full" }, { "Retry-After": "30" });
    if (!s.pub) {
      do { s.pub = randomToken(9); } while (publicById.has(s.pub));
      publicById.set(s.pub, s);
    }
    s.listing = {
      name: printable(body.name !== undefined && body.name !== "" ? body.name : s.name, 64),
      map: String(body.map || "").replace(/[^A-Za-z0-9_.+-]/g, "").slice(0, 32),
      players: clampInt(body.players, 0, 128), max: clampInt(body.max, 0, 128),
      password: body.password === true, requireAccount: body.requireAccount === true, directPublic: body.directPublic === true,
      updated: now(),
    };
    stats.listings++;
    return reply(res, 200, { ok: true, ttl: cfg.listing.ttlSeconds, id: s.pub });
  }

  // GET /v1/public: the listed sessions, most populated first; no address, no secret. Computed once per publicListCacheSeconds for everybody.
  function publicList(req, res) {
    if (!cfg.listing.enabled) return reply(res, 404, { error: "not found" });
    const lim = limitPublicList.hit(ipKey(clientAddress(req)));
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    const t = now();
    if (!publicCache || t - publicCache.at >= L.publicListCacheSeconds * 1000) {
      const list = [];
      for (const s of sessions.values()) {
        if (!listingLive(s)) continue;
        const l = s.listing;
        list.push({ id: s.pub, name: l.name, map: l.map, players: l.players, max: l.max, password: l.password, direct: l.directPublic && s.direct && cfg.direct.enabled, account: l.requireAccount });
      }
      list.sort((a, b) => (b.players - a.players) || (a.name < b.name ? -1 : a.name > b.name ? 1 : 0));
      publicCache = { at: t, text: JSON.stringify({ sessions: list.slice(0, L.listedMax) }) };
    }
    res.writeHead(200, { "Content-Type": "application/json", "Cache-Control": "no-store", "X-Content-Type-Options": "nosniff", "Content-Length": Buffer.byteLength(publicCache.text) });
    res.end(publicCache.text);
  }

  // POST /v1/public/join: a guest of a listed session gets a one-use, relay-only invite for it, bound to the account that asked (when there is one).
  // Unknown, unlisted, stale, gone and full all answer the same 404; the failures of an address are counted and block it.
  async function publicJoin(req, res, raw) {
    if (!cfg.listing.enabled) return reply(res, 404, { error: "not found" });
    const ipk = ipKey(clientAddress(req));
    const wait = blockedSeconds(limitPublicFail, ipk);
    if (wait) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(wait) });
    const lim = limitPublicJoinIp.hit(ipk);
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    if (!publicJoinGlobal.take(1)) return reply(res, 429, { error: "slow down" }, { "Retry-After": "5" });
    const refuse = () => {
      stats.publicRefused++;
      limitPublicFail.hit(ipk);
      return reply(res, 404, { error: "unavailable" });
    };
    const body = parseJson(raw);
    if (!body || typeof body.session !== "string" || body.session.length > 64) {
      limitPublicFail.hit(ipk);
      return reply(res, 400, { error: "bad request" });
    }
    const s = publicById.get(body.session);
    if (!s || !listingLive(s)) return refuse();
    let who = null;
    if (userClientAccount) who = await userClientAccount(req);
    if (!who && typeof body.account === "string" && body.account) who = await auth.account(body.account.slice(0, 200));
    if (s.listing && s.listing.requireAccount && !who) return reply(res, 401, { error: "account required" });
    if (who) {
      const la = limitPublicJoinAccount.hit("a" + who.id);
      if (!la.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(la.retryAfter) });
    }
    const ls = limitPublicJoinSession.hit(s.id);
    if (!ls.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(ls.retryAfter) });
    if (!listingLive(s)) return refuse();
    const live = s.publicInvites.size;
    if (live >= L.publicInvitesPerSession || s.publicFlows + live >= L.publicFlowsPerSession || s.flows.size + live >= L.flowsPerSession || flows.size >= L.flowsTotal) return refuse();
    let code;
    let hash;
    do {
      code = newCode();
      hash = codeHash(code);
    } while (invites.has(hash));
    const ttl = cfg.listing.inviteSeconds;
    const inv = {
      id: randomToken(6), hash, session: s, expires: now() + ttl * 1000, usesLeft: 1, label: "public", requireAccount: false,
      direct: s.listing.directPublic === true, createdAt: now(), public: true,
      account: who ? { id: who.id, name: String(who.name || "").slice(0, 32) } : null,
    };
    invites.set(hash, inv);
    s.invites.add(hash);
    s.publicInvites.add(hash);
    stats.publicJoins++;
    log("public.join", { session: s.id.slice(0, 6), invite: inv.id, account: inv.account ? inv.account.id : null });
    return reply(res, 200, { code: formatCode(code), expires: Math.floor(inv.expires / 1000), ttl, name: s.listing.name, map: s.listing.map, password: s.listing.password });
  }

  // Every way a redeem can fail answers the same body after a short random delay: unknown, expired, used up, revoked, host gone,
  // host full, wrong account rule. Nothing tells a guesser how close it was.
  async function redeem(req, res, raw) {
    const addr = clientAddress(req);
    const ipk = ipKey(addr);
    const lim = limitRedeem.hit(ipk);
    if (!lim.ok) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(lim.retryAfter) });
    const blocked = limitRedeemFail.entry(ipk, false);
    if (blocked && blocked.blockedUntil > now()) return reply(res, 429, { error: "slow down" }, { "Retry-After": String(Math.ceil((blocked.blockedUntil - now()) / 1000)) });
    const body = parseJson(raw);
    const refuse = async () => {
      stats.redeemFail++;
      limitRedeemFail.hit(ipk);
      const over = !failGlobal.take(1);
      await sleep(over ? 1500 + Math.random() * 1000 : 30 + Math.random() * 40);
      log("redeem.fail", { ip: tag(addr), tarpit: over });
      return reply(res, 404, { error: "invalid" });
    };
    if (!body) return refuse();
    const code = normaliseCode(body.code);
    if (!code) return refuse();
    const inv = invites.get(codeHash(code));
    const s = inv ? inv.session : null;
    const live = inv && s && sessions.has(s.id) && inv.expires > now() && inv.usesLeft > 0 && idleOk(s) && s.flows.size < L.flowsPerSession && flows.size < L.flowsTotal;
    if (!live) return refuse();
    // a public guest invite is good only while its session is still listed and has room for guests
    if (inv.public && (!listingLive(s) || s.publicFlows >= L.publicFlowsPerSession)) return refuse();
    // an invite that a signed-in visitor asked the public list for carries that visitor's account
    let account = inv.account || null;
    if (!account && typeof body.account === "string" && body.account) {
      account = await auth.account(body.account.slice(0, 200));
      if (!account && inv.requireAccount) return refuse();
    }
    if (inv.requireAccount && !account) return refuse();
    if (account && barred(s.accountId, account.id)) return refuse();
    if (!sessions.has(s.id)) return refuse();
    inv.usesLeft--;
    if (inv.usesLeft <= 0) dropInvite(inv);
    const answer = newFlow(s, { account, label: inv.label, invite: inv.id, direct: inv.direct && body.direct !== false, isPublic: inv.public === true });
    log("redeem.ok", { flow: answer.flow, invite: inv.id, direct: answer.direct });
    return reply(res, 200, answer);
  }

  // A joiner's flow: the host hears of it, and the answer is what the joiner's side needs.
  function newFlow(s, { account, label, invite = "", direct, isPublic = false, web = null, inviteHash = "" }) {
    // the engine gives a guest an address and a port out of this number (net_h9p2p.c), and port 0 is none
    const flowId = randomId32((n) => !(n & 0xffff) || flows.has(n) || sessionsByCtl.has(n));
    const f = {
      id: flowId, session: s, kJ: randomKey(), kH: hostFlowKey(s.hostKey, flowId), pairKey: randomKey(),
      jEndpoint: null, jWin: new ReplayWindow(), hWin: new ReplayWindow(), seqToJ: 1, seqToH: 1,
      direct: s.direct && direct && cfg.direct.enabled,
      account: account ? { id: account.id, name: String(account.name || "").slice(0, 32) } : null,
      label, invite: web ? invite : "", inviteHash, public: isPublic, createdAt: now(), lastSeen: now(), closed: false, rx: 0, tx: 0,
      pps: web ? new TokenBucket(L.webFlowPps, L.webFlowPpsBurst, now) : new TokenBucket(L.flowPps, L.flowPpsBurst, now),
      bps: web ? new TokenBucket(L.webFlowBps, L.webFlowBpsBurst, now) : new TokenBucket(L.flowBps, L.flowBpsBurst, now),
      web, webSeen: now(), gameSeen: now(), partOut: 0, partIn: null,
      unlatched: new TokenBucket(L.unlatchedPps, L.unlatchedBurst, now),
    };
    flows.set(flowId, f);
    s.flows.add(flowId);
    if (f.public) s.publicFlows++;
    stats.redeemOk++;
    pushEvent(s, { t: "joiner", flow: flowId, pairKey: b64(f.pairKey), label: f.label, invite, account: f.account, direct: f.direct, at: now(), ...(f.public ? { public: true } : {}), ...(web ? { web: true } : {}) });
    return {
      v: 1, flow: flowId, jKey: b64(f.kJ), pairKey: b64(f.pairKey), udp: cfg.publicUdp, now: now(),
      host: { name: s.name }, virtual: s.virtual, direct: f.direct, relay: s.relay,
      expiresIn: Math.floor(L.flowMaxSeconds), idleSeconds: L.flowIdleSeconds,
    };
  }

  // ---- the site's side: a session that carries a game server the site knows --------------------------------------

  const udpName = () => cfg.publicUdp.host + ":" + cfg.publicUdp.port;

  // The session of a game server that runs on a player's own PC: the site has checked whose it is. Asked again while it is open, the
  // same one once more. The server gets an address of its own for those who join it here (240.72.57.x, which no network
  // carries): a player's ids and proofs are made for that address, and the host's real one is told to nobody. null: no relay,
  // or no room. An account has one server here at a time.
  // web: whether that game takes browser players now; asked again with another answer, it changes at once.
  function openServer(server, account, { web = false } = {}) {
    if (!cfg.enabled || !cfg.relay.enabled) return null;
    let s = sessionOf(server);
    if (s && s.accountId !== account.id) {
      closeSession(s, "taken-over");
      s = null;
    }
    if (!s) {
      for (const x of [...sessions.values()]) if (x.server && x.accountId === account.id) closeSession(x, "again");
      if (sessions.size >= L.sessionsTotal) return null;
      s = newSession({ id: account.id, name: account.name, public: false }, { name: account.name, direct: false, relay: true });
      do { s.alias = "240.72.57." + crypto.randomInt(1, 255) + ":" + crypto.randomInt(1024, 65536); } while (aliases.has(s.alias));
      aliases.set(s.alias, s);
      byServer.set(server, s);
      s.server = server;
    }
    setWeb(s, web === true);
    return { udp: udpName(), flow: s.ctl, key: s.hostKey.toString("hex"), alias: s.alias };
  }

  function closeServer(server) {
    const s = byServer.get(server);
    if (s) closeSession(s, "host-closed");
  }

  const sessionOf = (server) => {
    const s = byServer.get(server);
    return s && sessions.has(s.id) && idleOk(s) && s.relay && cfg.relay.enabled ? s : null;
  };

  // A flow for an account the site lets into that server, and server, the address to connect to. One at a time per account: a
  // new one ends the old. null: the server is not carried now, or full.
  function joinServer(server, account, label = "") {
    const s = sessionOf(server);
    if (!s || barred(s.accountId, account.id)) return null;
    for (const id of [...s.flows]) {
      const f = flows.get(id);
      if (f && f.bound && f.account && f.account.id === account.id) closeFlow(f, "again");
    }
    if (s.flows.size >= L.flowsPerSession || flows.size >= L.flowsTotal) return null;
    const answer = newFlow(s, { account, label: printable(label, 32), direct: false });
    flows.get(answer.flow).bound = true;
    log("server.join", { flow: answer.flow, account: account.id });
    return { udp: udpName(), flow: answer.flow, key: Buffer.from(answer.jKey, "base64url").toString("hex"), server: s.alias };
  }

  // ---- browser players: the end of a flow that is no address ------------------------------------------------------
  //
  // h9web's lib/friendgames.js holds the browser's socket and the ticket that led to it; here is only the flow. A browser player
  // is always relayed, and neither end hears an address of the other.

  // The host takes browser players, or no more: then those who are in leave at once.
  function setWeb(s, on) {
    s.web = on;
    if (on) return;
    dropPasses(s);
    for (const id of [...s.flows]) { const f = flows.get(id); if (f && f.web) closeFlow(f, "no-browsers"); }
  }

  // An invite code of a browser player: the rules, limits and answers of redeem. What it gives is no flow yet, but the session it
  // is for (a pass, webJoin). A code whose host takes no browser players is not spent, and who lost the line comes back on the
  // code that let them in, spent or not.
  async function webRedeem({ ip, code: text, account }) {
    const ipk = ipKey(ip);
    const lim = limitRedeem.hit(ipk);
    if (!lim.ok) return { ok: false, error: "slow-down", retryAfter: lim.retryAfter };
    const wait = blockedSeconds(limitRedeemFail, ipk);
    if (wait) return { ok: false, error: "slow-down", retryAfter: wait };
    const code = typeof text === "string" ? normaliseCode(text.slice(0, 64)) : null;
    const hash = code ? codeHash(code) : "";
    const inv = hash ? invites.get(hash) : null;
    const again = hash ? [...sessions.values()].find((x) => { const b = backOf(x, account.id); return b && b.hash === hash; }) : null;
    const s = again || (inv ? inv.session : null);
    const live = s && sessions.has(s.id) && idleOk(s) && s.relay && cfg.relay.enabled && (again || (inv.expires > now() && inv.usesLeft > 0 && !inv.public));
    if (!live) {
      stats.redeemFail++;
      limitRedeemFail.hit(ipk);
      const over = !failGlobal.take(1);
      await sleep(over ? 1500 + Math.random() * 1000 : 30 + Math.random() * 40);
      return { ok: false, error: "invalid" };
    }
    const no = webNo(s, account.id);
    if (no) return { ok: false, error: no };
    const id = again ? s.webBack.get(account.id).invite : inv.id;
    if (!again) {
      inv.usesLeft--;
      if (inv.usesLeft <= 0) dropInvite(inv);
    }
    log("web.redeem", { session: s.id.slice(0, 6), invite: id, again: !!again });
    return { ok: true, pass: webPass(s, account.id, id, hash), label: again ? "" : inv.label, name: s.name };
  }

  // why that account cannot come into that session now, "" when it can
  function webNo(s, accountId) {
    if (!s.web) return "no-browsers";
    const out = barred(s.accountId, accountId);
    if (out) return out;
    if (!webDayLeft(s, accountId)) return "day-cap";
    const own = [...s.flows].some((id) => { const f = flows.get(id); return f && f.web && f.account.id === accountId; });
    return own || (s.webFlows < L.webFlowsPerSession && s.flows.size < L.flowsPerSession && flows.size < L.flowsTotal) ? "" : "full";
  }

  // The permission to come in once, for the time a ticket needs: friendgames.js holds it, the host's revoke takes it back
  function webPass(s, accountId, invite = "", hash = "") {
    dropPasses(s, (p) => p.accountId === accountId);
    const pass = randomToken(16);
    passes.set(pass, { session: s, accountId, invite, hash, until: now() + 60000 });
    return pass;
  }

  function dropPasses(s, match = () => true) {
    let n = 0;
    for (const [k, p] of passes) if (p.session === s && match(p)) { passes.delete(k); n++; }
    return n;
  }

  // Into a player's own game that takes browser players now, by the server the site knows: a pass, or why not
  function webOf(server, accountId) {
    const s = sessionOf(server);
    if (!s) return { ok: false, error: "away" };
    const no = webNo(s, accountId);
    return no ? { ok: false, error: no } : { ok: true, pass: webPass(s, accountId), name: s.name };
  }

  // Lost the line there, and may still come back
  const backOf = (s, accountId) => { const b = s.webBack.get(accountId); return b && b.until > now() ? b : null; };
  const webBack = (server, accountId) => { const s = sessionOf(server); return !!s && !!backOf(s, accountId); };

  // ---- who stays out: kicked for a while or until the host lets them in again, banned for the ban's time --------------------------

  function bar(host, { id: guest, name = "" }, why, minutes) {
    let m = bars.get(host);
    if (!m) bars.set(host, m = new Map());
    const was = m.get(guest), min = Math.max(0, Math.floor(Number(minutes) || 0));
    const b = why === "ban" ? { ban: true, name, until: min ? now() + min * 60000 : Infinity } : { ban: false, name, until: now() + L.kickSeconds * 1000 };
    if (was && was.ban && !b.ban && was.until > now()) return; // a kick does not shorten a ban
    m.delete(guest);
    m.set(guest, b);
    // so many of each kind: a kick never pushes out a ban
    const same = [...m].filter(([, x]) => x.ban === b.ban);
    if (same.length > L.bansPerHost) m.delete((same.find(([, x]) => x.until <= now()) || same[0])[0]);
    if (b.ban) saveBans();
    for (const s of sessions.values()) if (s.accountId === host) { s.webBack.delete(guest); dropPasses(s, (p) => p.accountId === guest); }
    log("host.bar", { host, guest, why, minutes: b.ban ? min : 0 });
  }

  // Whose flow it was in the last minutes: match(flow id, account), the newest. null: nobody's
  function recentAccount(s, match) {
    let found = null;
    for (const [id, r] of s.recent) if (r.until > now() && match(id, r.account)) found = r.account;
    return found;
  }

  // A kick or a ban of that player: they stay out, and every flow of theirs in this session ends. How many ended
  function putOut(s, account, why, minutes) {
    bar(s.accountId, account, why, minutes);
    let n = 0;
    for (const id of [...s.flows]) {
      const f = flows.get(id);
      if (f && f.account && f.account.id === account.id) { closeFlow(f, "kicked"); n++; }
    }
    return n;
  }

  // "" or why that guest stays out
  function barred(host, guest) {
    const b = bars.get(host) && bars.get(host).get(guest);
    return !b || b.until <= now() ? "" : b.ban ? "banned" : "kicked";
  }

  // Kicked before, and wanted again: by a new invite (guest null: all) or because the leader takes them along. A ban stays
  function pardon(host, guest) {
    const m = bars.get(host);
    if (m) for (const [g, b] of [...m]) if (!b.ban && (guest === null || g === guest)) m.delete(g);
  }

  // POST /v1/host/unban { name }: the host lets that account in again, or with "*" everybody. Without a name the answer is only who is out
  function hostUnban(res, s, body) {
    const m = bars.get(s.accountId) || new Map(), name = typeof body.name === "string" ? body.name.toLowerCase() : "";
    let n = 0;
    for (const [g, b] of [...m]) if (name === "*" || (name && b.name.toLowerCase() === name)) { m.delete(g); n++; }
    if (n) saveBans();
    const out = [...m.values()].filter((b) => b.until > now()).slice(-50).map((b) => ({ name: b.name, ban: b.ban, minutes: b.until === Infinity ? 0 : Math.ceil((b.until - now()) / 60000) }));
    return reply(res, 200, { ok: true, unbarred: n, out });
  }

  function saveBans() {
    if (!banStore) return;
    const list = [];
    for (const [h, m] of bars) for (const [g, b] of m) if (b.ban && b.until > now()) list.push([h, g, b.until === Infinity ? 0 : b.until, b.name]);
    try { banStore.save(list); } catch (e) { log("bans.save_error", { error: String(e && e.message) }); }
  }
  if (banStore) {
    try {
      let bad = 0;
      for (const line of banStore.load() || []) {
        const [h, g, until, name] = Array.isArray(line) ? line : [];
        if (!Number.isInteger(h) || !Number.isInteger(g) || !Number.isFinite(until) || until < 0) { bad++; continue; }
        if (until && until <= now()) continue;
        if (!bars.has(h)) bars.set(h, new Map());
        bars.get(h).set(g, { ban: true, name: String(name || ""), until: until || Infinity });
      }
      if (bad) log("bans.bad_lines", { lines: bad });
    } catch (e) {
      // the list is there and cannot be had: nothing is written over it
      banStore = null;
      log("bans.load_error", { error: String(e && e.message) });
    }
  }

  // A browser player comes in. sink: { data(payload), closed(reason) }. One flow per account and host: a new one ends the old.
  // The answer: { flow, address (made up, the one the game connects to), send(payload), close() }, or { error }.
  // The pass is used up, whatever comes of it.
  function webJoin(pass, { account, label = "" }, sink) {
    const p = passes.get(pass);
    passes.delete(pass);
    if (!p || p.until <= now() || p.accountId !== account.id) return { error: "no-pass" };
    const s = p.session;
    if (!sessions.has(s.id) || !idleOk(s) || !s.relay || !cfg.relay.enabled) return { error: "away" };
    const no = webNo(s, account.id);
    if (no) return { error: no };
    for (const id of [...s.flows]) {
      const f = flows.get(id);
      if (f && f.web && f.account.id === account.id) closeFlow(f, "again");
    }
    s.webBack.delete(account.id);
    if (!s.webAddress) {
      s.webAddress = s.alias;
      while (!s.webAddress || (!s.alias && webAddressTaken(s, s.webAddress))) s.webAddress = "240.72.57." + crypto.randomInt(1, 255) + ":" + crypto.randomInt(1024, 65536);
      s.webPps = new TokenBucket(L.webHostPps, L.webHostPpsBurst, now);
      s.webBps = new TokenBucket(L.webHostBps, L.webHostBpsBurst, now);
    }
    const answer = newFlow(s, { account, label: printable(label, 32), invite: p.invite, inviteHash: p.hash, direct: false, web: sink });
    const f = flows.get(answer.flow);
    s.webFlows++;
    log("web.join", { flow: f.id, account: account.id });
    return { flow: f.id, address: s.webAddress, send: (payload) => fromWeb(f, payload), close: (reason = "joiner-left") => closeFlow(f, reason) };
  }

  function webAddressTaken(s, address) {
    if (aliases.has(address)) return true;
    for (const x of sessions.values()) if (x !== s && x.webAddress === address) return true;
    return false;
  }

  // The guest of that flow is out of the host's game. why: left, kick or ban with its minutes (0: for ever). The host names the way they
  // came in on, never an id: anybody can carry another player's id. Whose flow it is stands here, also for some minutes after its end,
  // and only in that game's own session. A leave ends a browser player's flow and nobody else's: who is back already is on another one.
  // The answer: { account: its number or null, ended: how many flows }
  function webGone(server, flow, { why = "left", minutes = 0 } = {}) {
    const s = byServer.get(server), f = s && flows.get(flow), live = !!f && f.session === s;
    const account = live ? f.account : s ? recentAccount(s, (id) => id === flow) : null;
    if (!account) return { account: null, ended: 0 };
    if (why !== "left") return { account: account.id, ended: putOut(s, account, why, minutes) };
    if (!live || !f.web) return { account: account.id, ended: 0 };
    closeFlow(f, "left");
    return { account: account.id, ended: 1 };
  }

  function webHas(server, accountId) {
    const s = byServer.get(server);
    return !!s && [...s.flows].some((id) => { const f = flows.get(id); return !!f && !!f.web && f.account.id === accountId; });
  }

  const today = () => Math.floor(now() / 86400000);
  function dayOf(map, key) {
    let d = map.get(key);
    if (!d || d.day !== today()) map.set(key, d = { day: today(), bytes: 0 });
    return d;
  }
  const webPart = L.relayBytesPerAccountPerDay * L.webDayShare;
  const webDayLeft = (s, guest) => dayOf(webDaily, s.accountId).bytes < webPart && dayOf(webGuestDaily, s.accountId + ":" + guest).bytes < webPart * L.webGuestShare;

  // The guest's part, the browser players' part of the host's day, and the host's day as a whole
  function webDay(f, n) {
    const s = f.session, all = dayOf(webDaily, s.accountId), own = dayOf(webGuestDaily, s.accountId + ":" + f.account.id);
    if (all.bytes + n > webPart || own.bytes + n > webPart * L.webGuestShare) return false;
    all.bytes += n;
    own.bytes += n;
    return addRelayBytes(s.accountId, n);
  }

  function webBudget(f, n) {
    if (!f.pps.take(1)) return "web-rate";
    if (!f.bps.take(n + 28)) return "web-bytes";
    if (!f.session.webPps.take(1) || !f.session.webBps.take(n + 28)) return "web-host-rate";
    if (webDay(f, n)) return "";
    // nothing more today: said at once, and not a picture that stands still
    closeFlow(f, "day-cap");
    return "web-day-cap";
  }

  // A packet of the browser's game: to the host's end of this flow. false: dropped
  function fromWeb(f, payload) {
    if (f.closed) return false;
    f.webSeen = f.lastSeen = now();
    f.rx++;
    const s = f.session, no = (why) => { drop(why); return false; };
    if (!payload.length || payload.length > WEB_PACKET) return no("web-size");
    const why = webBudget(f, payload.length);
    if (why) return no(why);
    if (!s.hostEndpoint) return no("no-peer");
    // the engine of a player's own game takes a long packet in parts (net_h9p2p.c); behind the helper the game's own limit counts
    if (payload.length > PART && !s.server) return no("web-size");
    // a packet that looks like a part is the relay's to make, never the browser's
    if (payload.length >= 4 && payload.readInt32LE(0) === -9) return no("web-part");
    const parts = payload.length > PART ? Math.ceil(payload.length / PART) : 1;
    f.partOut = (f.partOut + 1) & 0xffff;
    for (let i = 0; i < parts; i++) {
      let p = payload;
      if (parts > 1) p = Buffer.concat([PART_MARK, Buffer.from([f.partOut >> 8, f.partOut & 255, i, parts]), payload.subarray(i * PART, (i + 1) * PART)]);
      udpSend(encode({ type: T.DATA, flags: 0, flow: f.id, seq: f.seqToH++, payload: p }, f.kH), s.hostEndpoint.port, s.hostEndpoint.ip);
    }
    f.tx++;
    stats.relayed++;
    stats.relayedBytes += payload.length;
    return true;
  }

  // A packet of the host's game: to the browser, whole
  function toWeb(f, payload) {
    const why = webBudget(f, payload.length);
    if (why) return drop(why);
    const whole = f.session.server ? joinParts(f, payload) : payload;
    if (!whole) return;
    // the game talks to a player who is in it all the time; to somebody it has thrown out it only answers questions (-1 in front, -2
    // when the answer is long and comes split)
    const mark = whole.length >= 4 ? whole.readInt32LE(0) : -1;
    if (mark !== -1 && mark !== -2 && mark !== -9) f.gameSeen = now();
    f.tx++;
    stats.relayed++;
    stats.relayedBytes += whole.length;
    try { f.web.data(whole); } catch (e) { log("web.sink_error", { error: String(e && e.message) }); }
  }

  // As H9P_Whole of net_h9p2p.c: null while parts are missing, or when they make no sense
  function joinParts(f, p) {
    if (p.length < 4 || p.readInt32LE(0) !== -9) return p;
    if (p.length <= 8) return null;
    const id = p.readUInt16BE(4), part = p[6], parts = p[7], body = p.subarray(8);
    if (parts < 2 || parts > PARTS || part >= parts || (part === parts - 1 ? body.length > PART : body.length !== PART)) return null;
    if (!f.partIn || f.partIn.id !== id || f.partIn.list.length !== parts) f.partIn = { id, list: new Array(parts).fill(null), have: 0 };
    const w = f.partIn;
    if (w.list[part]) return null;
    w.list[part] = Buffer.from(body);
    if (++w.have < parts) return null;
    f.partIn = null;
    return Buffer.concat(w.list);
  }

  // ---- UDP -------------------------------------------------------------------------------------------------------

  function onPacket(msg, rinfo) {
    stats.rx++;
    const h = decodeHeader(msg);
    if (!h) return drop("shape");
    const src = { ip: rinfo.address, port: rinfo.port };
    if (!cfg.allowPrivatePeers && !publicUnicast(src.ip)) return drop("source-not-public");

    // The host's own session-level HELLO / KEEPALIVE / CLOSE: key = hostKey
    if (h.host) {
      const sess = sessionsByCtl.get(h.flow);
      if (sess) return onHostCtl(sess, h, msg, src);
    }
    const f = flows.get(h.flow);
    if (!f || f.closed) return drop("noflow");
    // a browser player's end is no address: nothing that says it is that end comes from the network
    if (f.web && !h.host) return drop("web-flow");
    // A packet from the address this end of the flow last proved itself from goes straight to the tag check. A packet from any other
    // address (a forger who has learned the flow id, or the first packet from a new NAT mapping) has a small allowance per flow, so
    // forged packets for a flow cannot crowd out that flow's real ones, and cost the HMAC budget little.
    const latched = h.host ? f.session.hostEndpoint : f.jEndpoint;
    if (!(latched && latched.ip === src.ip && latched.port === src.port) && !f.unlatched.take(1)) return drop("flow-unlatched");
    if (!verifyBudget.take(1)) return drop("verify-budget");
    const key = h.host ? f.kH : f.kJ;
    if (!verify(msg, key)) return drop("badtag");
    const win = h.host ? f.hWin : f.jWin;
    if (!win.accept(h.seq)) return drop("replay");
    // the flow's own packet budget is charged for packets that verified only: forged packets cannot starve the real ones
    // (a browser player's flow has its own budgets: webBudget)
    if (!f.web && !f.pps.take(1)) return drop("flow-rate");
    f.lastSeen = now();
    f.session.lastSeen = h.host ? now() : f.session.lastSeen;
    f.rx++;
    const ep = h.host ? f.session.hostEndpoint : f.jEndpoint;
    switch (h.type) {
      case T.HELLO: {
        if (h.host) f.session.hostEndpoint = src; else f.jEndpoint = src;
        if (msg.length < MIN_HELLO) return drop("hello-short");
        const p = payloadOf(msg);
        udpSend(encode({ type: T.HELLO_ACK, flags: h.host ? 0 : F_HOST, flow: f.id, seq: h.host ? f.seqToH++ : f.seqToJ++, payload: ackPayload(src.ip, src.port, p.subarray(0, 8)) }, key), src.port, src.ip);
        if (h.wantPeer) sendPeerInfo(f);
        return;
      }
      case T.KEEPALIVE:
        if (h.host) f.session.hostEndpoint = src; else f.jEndpoint = src;
        return;
      case T.CLOSE:
        return closeFlow(f, h.host ? "kicked" : "joiner-left");
      case T.DATA: {
        if (!f.session.relay || !cfg.relay.enabled) return drop("relay-off");
        const payload = payloadOf(msg);
        if (f.web) {
          f.session.hostEndpoint = src;
          return toWeb(f, payload);
        }
        if (!f.bps.take(payload.length + 28)) return drop("flow-bytes");
        if (!addRelayBytes(f.session.accountId, payload.length)) return drop("account-day-cap");
        if (h.host) f.session.hostEndpoint = src; else f.jEndpoint = src;
        const to = h.host ? f.jEndpoint : f.session.hostEndpoint;
        if (!to) return drop("no-peer");
        const out = h.host
          ? encode({ type: T.DATA, flags: F_HOST, flow: f.id, seq: f.seqToJ++, payload }, f.kJ)
          : encode({ type: T.DATA, flags: 0, flow: f.id, seq: f.seqToH++, payload }, f.kH);
        udpSend(out, to.port, to.ip);
        f.tx++;
        stats.relayed++;
        stats.relayedBytes += payload.length;
        return;
      }
      default:
        return drop("type");
    }
    void ep;
  }

  function onHostCtl(s, h, msg, src) {
    const latched = s.hostEndpoint;
    if (!(latched && latched.ip === src.ip && latched.port === src.port) && !s.unlatched.take(1)) return drop("flow-unlatched");
    if (!verifyBudget.take(1)) return drop("verify-budget");
    if (!verify(msg, s.hostKey)) return drop("badtag");
    if (!s.hostWin.accept(h.seq)) return drop("replay");
    s.lastSeen = now();
    s.hostEndpoint = src;
    if (h.type === T.HELLO) {
      if (msg.length < MIN_HELLO) return drop("hello-short");
      udpSend(encode({ type: T.HELLO_ACK, flags: 0, flow: s.ctl, seq: s.seqCtl++, payload: ackPayload(src.ip, src.port, payloadOf(msg).subarray(0, 8)) }, s.hostKey), src.port, src.ip);
    }
  }

  // Both ends are told the other's address, only when the service, the host's session, the invite and the joiner all allow it,
  // and only to a peer whose packets verified. A relay-only flow never gets here.
  function sendPeerInfo(f) {
    const s = f.session;
    if (!f.direct || !s.hostEndpoint || !f.jEndpoint) return;
    if (!cfg.allowPrivatePeers && (!publicUnicast(s.hostEndpoint.ip) || !publicUnicast(f.jEndpoint.ip))) return;
    udpSend(encode({ type: T.PEER_INFO, flags: F_HOST, flow: f.id, seq: f.seqToJ++, payload: peerPayload(s.hostEndpoint.ip, s.hostEndpoint.port) }, f.kJ), f.jEndpoint.port, f.jEndpoint.ip);
    udpSend(encode({ type: T.PEER_INFO, flags: 0, flow: f.id, seq: f.seqToH++, payload: peerPayload(f.jEndpoint.ip, f.jEndpoint.port) }, f.kH), s.hostEndpoint.port, s.hostEndpoint.ip);
    stats.punchInfo++;
  }

  // ---- housekeeping ----------------------------------------------------------------------------------------------

  function sweep() {
    const t = now();
    for (const inv of [...invites.values()]) {
      if (inv.expires <= t) dropInvite(inv);
    }
    for (const f of [...flows.values()]) {
      // a browser player's: silent at either end. The game's end goes silent for whom it let go, reported or not
      if (f.web && t - Math.min(f.webSeen, f.gameSeen) > L.webIdleSeconds * 1000) closeFlow(f, "idle");
      else if (t - f.lastSeen > L.flowIdleSeconds * 1000) closeFlow(f, "idle");
      else if (t - f.createdAt > L.flowMaxSeconds * 1000) closeFlow(f, "expired");
    }
    for (const s of [...sessions.values()]) {
      if (!idleOk(s)) closeSession(s, "idle");
      else if (t - s.createdAt > L.sessionMaxSeconds * 1000) closeSession(s, "expired");
    }
    for (const s of sessions.values()) if (s.listing && !listingLive(s)) unlist(s);
    for (const [k, p] of passes) if (p.until <= t) passes.delete(k);
    for (const s of sessions.values()) for (const [who, b] of s.webBack) if (b.until <= t) s.webBack.delete(who);
    for (const s of sessions.values()) for (const [id, r] of s.recent) if (r.until <= t) s.recent.delete(id);
    for (const [h, m] of bars) {
      for (const [g, b] of m) if (b.until <= t) m.delete(g);
      if (!m.size) bars.delete(h);
    }
    for (const map of [webDaily, webGuestDaily]) for (const [k, d] of map) if (d.day !== today()) map.delete(k);
    limitOpen.sweep(); limitInvite.sweep(); limitRedeem.sweep(); limitRedeemFail.sweep();
    limitListing.sweep(); limitPublicList.sweep(); limitPublicJoinIp.sweep(); limitPublicJoinAccount.sweep(); limitPublicJoinSession.sweep(); limitPublicFail.sweep();
  }

  // For h9web: an account that is suspended or signed out everywhere loses its sessions at once.
  function closeAccountSessions(accountId, reason = "account") {
    for (const s of [...sessions.values()]) if (s.accountId === accountId) closeSession(s, reason);
  }

  // The account is deleted: whom it banned, and where it was banned
  function forgetAccount(accountId) {
    let n = bars.delete(accountId) ? 1 : 0;
    for (const m of bars.values()) if (m.delete(accountId)) n++;
    if (n) saveBans();
  }

  async function start() {
    if (!cfg.enabled || udp) return { udp: null };
    udp = dgram.createSocket({ type: "udp4", reuseAddr: false });
    udp.on("message", (m, r) => { try { onPacket(m, r); } catch (e) { drop("exception"); log("udp.error", { error: String(e && e.message) }); } });
    udp.on("error", (e) => log("udp.socket_error", { error: e.message }));
    await new Promise((resolve, reject) => {
      udp.once("error", reject);
      udp.bind(cfg.bind.udp.port, cfg.bind.udp.host, () => { udp.off("error", reject); resolve(); });
    });
    timer = setInterval(sweep, 1000);
    timer.unref();
    return { udp: udp.address() };
  }

  async function stop() {
    if (stopped) return;
    stopped = true;
    if (timer) clearInterval(timer);
    for (const s of [...sessions.values()]) closeSession(s, "shutdown");
    if (udp) { try { udp.close(); } catch (e) { /* closed */ } udp = null; }
  }

  return {
    handleHttp, start, stop, sweep, closeAccountSessions, forgetAccount, openServer, closeServer, joinServer,
    webRedeem, webOf, webJoin, webGone, webHas, webBack, barred: (server, accountId) => { const s = byServer.get(server); return s ? barred(s.accountId, accountId) : ""; }, pardon,
    carries: (server) => !!sessionOf(server),
    // seconds since the host's game was last heard of (it speaks every 8); null: not carried
    silent: (server) => { const s = sessionOf(server); return s ? Math.floor((now() - s.lastSeen) / 1000) : null; },
    aliasOf: (server) => { const s = sessionOf(server); return s ? s.alias : null; },
    config: cfg,
    stats: () => ({ ...stats, drops: { ...stats.drops }, sessions: sessions.size, flows: flows.size, invites: invites.size, listed: listedCount() }),
    // test hooks: read-only views
    _debug: { sessions, flows, invites, publicById },
    MAX_PAYLOAD, unb64,
  };
}
