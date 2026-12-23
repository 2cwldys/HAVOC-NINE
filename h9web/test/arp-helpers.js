// What the central ARP database's tests share: the service with three servers and their keys, signed calls, and proven players.

import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { startApp, request } from "./helpers.js";
import { migrate, transaction } from "../lib/db.js";
import { HttpError, clientIp } from "../lib/http.js";
import { RateLimiter, ipKey } from "../lib/ratelimit.js";
import { serverClientId } from "../lib/playerid.js";
import { parseAddress } from "../lib/servers.js";
import { serversHook } from "../lib/modules.js";
import { createPresence, MIGRATIONS, DEFAULTS } from "../modules/presence/index.js";
import { writeKeys } from "../modules/presence/keys.js";

export const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };
export const CORE_ROOMY = { signupPerIp: ROOMY, loginPerIp: ROOMY, loginPerUser: ROOMY };
export const roomy = () => Object.fromEntries(Object.keys(DEFAULTS.limits).map((k) => [k, ROOMY]));
export const DEV1 = "11".repeat(16);
export const A = "203.0.113.10:27015";
export const B = "203.0.113.20:27015";
export const C = "203.0.113.30:27015"; // enrolled, never reports: not authenticated
export const KEYS = { [A]: crypto.randomBytes(32).toString("hex"), [B]: crypto.randomBytes(32).toString("hex"), [C]: crypto.randomBytes(32).toString("hex") };

export const hmacHex = (key, text) => crypto.createHmac("sha256", key).update(text).digest("hex");
export const randomHex = (n) => crypto.randomBytes(n).toString("hex");

export async function app(settings = {}, { peers = null, byLinkToken, friends = null, targets = {} } = {}) {
  const t = await startApp({ limits: CORE_ROOMY }, { servers: [{ name: "Hive", address: A, target: targets[A] }, { name: "Port", address: B, target: targets[B] }, { name: "Other", address: C, target: targets[C] }] });
  const clock = { ms: Date.now() };
  migrate(t.app.db, "presence", MIGRATIONS, {});
  const dataDir = path.join(t.config.dataDir, "modules", "presence");
  const core = t.app.accounts;
  const make = () => createPresence({
    db: t.app.db,
    transaction: (fn) => transaction(t.app.db, fn),
    router: t.app.router.scoped(["/api/presence"]),
    auth: t.app.auth,
    accounts: {
      getById: core.getById, getByUsername: core.getByUsername, publicView: core.publicView, isBanned: core.isBanned,
      clientIdIndex: t.app.clientIds.clientIdIndex, verifyIdProof: core.verifyIdProof, nameInUse: core.nameInUse, byLinkToken,
    },
    peers,
    friends,
    servers: serversHook({ servers: t.app.servers, status: t.app.status }),
    events: t.app.events,
    audit: t.app.audit,
    log: t.app.log.child("presence"),
    settings: { limits: roomy(), cacheSeconds: 0, ...settings },
    dataDir,
    http: { HttpError, clientIp: (req) => clientIp(req, t.config.trustProxy) },
    limits: { RateLimiter, ipKey },
    now: () => clock.ms,
  });
  const p = make();
  p.start();
  writeKeys(path.join(dataDir, "server-keys.json"), new Map(Object.entries(KEYS).map(([k, key]) => [k, { key, created: "2026-12-01T00:00:00Z" }])));
  p.keys.touch();
  return { ...t, p, clock, sec: () => Math.floor(clock.ms / 1000), advance(seconds) { clock.ms += seconds * 1000; }, async close() { this.p.stop(); await t.close(); },
    // h9web is started again on the same database: what was in memory alone is gone
    again() {
      this.p.stop();
      t.app.router.routes = t.app.router.routes.filter((r) => !r.pattern.startsWith("/api/presence"));
      this.p = make();
      this.p.start();
      this.p.keys.touch();
    } };
}

// A game that this account runs on its own PC, enrolled (enroll.js).
export function listen(t, server, name) {
  t.app.db.prepare("INSERT INTO presence_enrolled (server, server_id, live_salt, live_since, approved, listen, owner_id, created_at) VALUES (?, ?, ?, ?, 1, 1, ?, ?)")
    .run(server, "listen" + randomHex(3), randomHex(8), t.sec(), t.app.accounts.getByUsername(name).id, t.sec());
  KEYS[server] = t.p.enrollment.reportKey(server).key;
}

export function call(t, route, server, fields = {}) {
  const body = JSON.stringify({ v: 1, server, ts: t.sec(), nonce: randomHex(8), ...fields });
  return request(t.base, "POST", "/api/presence/" + route, { body, origin: null, headers: { "x-h9-server": server, "x-h9-signature": hmacHex(KEYS[server], body) } });
}

export async function report(t, server, players, more = {}) {
  t.advance(1);
  const body = JSON.stringify({ v: 1, server, ts: t.sec(), map: "h9_tsrp_hive", mode: "Roleplay", players, ...more });
  const r = await request(t.base, "POST", "/api/presence/report", { body, origin: null, headers: { "x-h9-server": server, "x-h9-signature": hmacHex(KEYS[server], body) } });
  assert.equal(r.status, 200, r.text);
  return r;
}

export const pidOf = (t, name) => t.app.accounts.playerId(t.app.accounts.getByUsername(name));
export const clientIdFor = (pid, server) => serverClientId(pid, parseAddress(server).bytes);
export function player(t, name, server, slot, device) {
  const pid = pidOf(t, name);
  const e = { id: clientIdFor(pid, server), slot, name, joined: t.sec() - 5, time: 5 };
  if (device) {
    const nonce = t.sec().toString(16).padStart(8, "0") + randomHex(12);
    const mask = crypto.createHmac("sha256", pid).update("h9dev1:" + nonce).digest();
    const dm = Buffer.from(device, "hex");
    for (let i = 0; i < 16; i++) dm[i] ^= mask[i];
    const devmask = dm.toString("hex");
    Object.assign(e, { nonce, devmask, proof: hmacHex(pid, "h9proof1:" + nonce + ":" + server + ":" + devmask) });
    t.app.db.prepare("INSERT OR IGNORE INTO presence_proof_nonces (nonce, server, issued_at) VALUES (?, ?, ?)").run(nonce, server, t.sec());
  }
  return e;
}
