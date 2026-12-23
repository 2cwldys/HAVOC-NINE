// Browser players in a game on a player's own PC (lib/friendgames.js, the web part of p2p/lib/service.js), attacks included: who gets a
// ticket, what a ticket is good for, what the socket passes and what it drops, and everything that ends it.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import crypto from "node:crypto";
import dgram from "node:dgram";
import { EventEmitter } from "node:events";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { startApp, request, signup, rawUpgrade, openRelay, frame, sleep, until, ORIGIN, udpEcho } from "./helpers.js";
import { createFriendGames, TICKET_SECONDS } from "../lib/friendgames.js";
import { createService } from "../../p2p/lib/service.js";
import { encode, decodeHeader, helloPayload, payloadOf, hostFlowKey, verify, T, F_HOST } from "../../p2p/lib/wire.js";

const MODULES = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "modules");
const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };
const LIMITS = Object.fromEntries(["signupPerIp", "loginPerIp", "loginPerUser", "linkStartPerIp", "linkPollPerIp", "linkStatusPerIp", "linkCodePerAccount", "linkCodePerIp", "upgradePerIp"].map((k) => [k, ROOMY]));
const PATH = "/webclient/relay?friend=1";

async function freeUdpPort() {
  const s = dgram.createSocket("udp4");
  await new Promise((r) => s.bind(0, "127.0.0.1", r));
  const p = s.address().port;
  await new Promise((r) => s.close(r));
  return p;
}

async function link(t, cookie, device) {
  const s = await request(t.base, "GET", "/api/link/start?v=1&device=" + device + "&os=windows", { origin: null });
  assert.equal((await request(t.base, "POST", "/api/link/approve", { body: { code: s.json.userCode }, cookie })).status, 200);
  return (await request(t.base, "GET", "/api/link/poll?code=" + encodeURIComponent(s.json.deviceCode), { origin: null })).json.token;
}

function signed(t, sess, p, body = {}) {
  const raw = Buffer.from(JSON.stringify(body));
  const ts = String(Date.now()), n = crypto.randomBytes(8).toString("hex"), key = Buffer.from(sess.hostKey, "base64url");
  const m = crypto.createHmac("sha256", key).update("POST\n" + p + "\n" + ts + "\n" + n + "\n" + crypto.createHmac("sha256", key).update(Buffer.concat([Buffer.from("body\n"), raw])).digest("hex")).digest("hex");
  return request(t.base, "POST", "/api/p2p" + p, { origin: null, body, headers: { "X-H9-Sig": "s=" + sess.session + ";t=" + ts + ";n=" + n + ";m=" + m } });
}

describe("browser players in friends' games", () => {
  let t, udpPort, outsider;
  const who = {}, hosts = [];
  const flag = (on) => t.app.siteFlags.set("friendgames", on);

  // a host's end: the session, its UDP socket, what came in as { flow, payload }
  async function host(name, { web = true } = {}) {
    const o = await request(t.base, "POST", "/api/p2p/v1/host/open", { origin: null, headers: { Authorization: "Bearer " + who[name].link }, body: { v: 1, name: name + "'s game", web } });
    assert.equal(o.status, 200, o.text);
    const sess = o.json, key = Buffer.from(sess.hostKey, "base64url"), got = [], closed = [], seq = new Map(), froms = new Set();
    const sock = dgram.createSocket("udp4");
    await new Promise((r) => sock.bind(0, "127.0.0.1", r));
    const out = (type, flow, payload, k) => {
      const n = (seq.get(flow) || 0) + 1;
      seq.set(flow, n);
      sock.send(encode({ type, flags: F_HOST, flow, seq: n, payload }, k), udpPort, "127.0.0.1");
    };
    sock.on("message", (m, r) => {
      froms.add(r.port);
      const h = decodeHeader(m);
      if (h.flow === sess.ctl) return;
      assert.ok(verify(m, hostFlowKey(key, h.flow)), "what reaches the host verifies");
      if (h.type === T.DATA) got.push({ flow: h.flow, payload: Buffer.from(payloadOf(m)) });
      if (h.type === T.CLOSE) closed.push(h.flow);
    });
    out(T.HELLO, sess.ctl, helloPayload(crypto.randomBytes(8)), key);
    await until(() => froms.size > 0);
    const h = {
      sess, got, closed, froms,
      send: (flow, payload) => out(T.DATA, flow, payload, hostFlowKey(key, flow)),
      invite: async (body = {}) => { const r = await signed(t, sess, "/v1/host/invite", { label: "friend", ...body }); assert.equal(r.status, 200, r.text); return r.json.code; },
      call: (p, body) => signed(t, sess, p, body),
      events: async () => (await signed(t, sess, "/v1/host/poll", { wait: 1 })).json.events,
      close: async () => { await signed(t, sess, "/v1/host/close", {}); try { sock.close(); } catch (e) { /* closed */ } },
    };
    hosts.push(h);
    return h;
  }

  const spend = (name, code, more = {}) => request(t.base, "POST", "/api/p2p/web/invite", { body: { code }, cookie: who[name].cookie, ...more });
  const ticket = async (name, code) => { const r = await spend(name, code); assert.equal(r.status, 200, r.text); return r.json.ticket; };
  const socket = async (name) => {
    const ws = await openRelay(t.port, who[name].cookie, { pathname: PATH });
    const next = ws.next;
    ws.next = async (ms) => Buffer.from(await next(ms));
    ws.over = null;
    ws.closed.then((c) => { ws.over = c; });
    return ws;
  };
  // the browser's way in: the ticket as the first message, the answer is the game's made-up address
  async function enter(name, tk) {
    const ws = await socket(name);
    ws.send(tk);
    const m = await ws.next();
    assert.equal(m.length, 6, "the first answer is the address alone");
    assert.equal(m.subarray(0, 3).join("."), "240.72.57");
    return Object.assign(ws, { at: m, say: (payload) => ws.send(Buffer.concat([m, Buffer.from(payload)])) });
  }
  const closedWith = async (ws, code) => { await until(() => ws.over); assert.equal(ws.over.code, code, JSON.stringify(ws.over)); };

  before(async () => {
    udpPort = await freeUdpPort();
    outsider = await udpEcho();
    t = await startApp({
      limits: LIMITS, link: { maxPendingPerIp: 1000 }, relay: { abuseCloseSeconds: 2, friendLimits: { tries: ROOMY, upgrades: ROOMY } }, modules: ["p2p"],
      moduleSettings: { p2p: { enabled: true, allowPrivatePeers: true, publicUdp: { host: "127.0.0.1", port: udpPort }, bind: { udp: { host: "127.0.0.1", port: udpPort } },
        limits: { sessionsPerAccount: 60, openPerAccount: ROOMY, invitePerSession: ROOMY, redeemPerIp: ROOMY, redeemFailPerIp: ROOMY } } },
    }, { modulesDir: MODULES, servers: [{ name: "Hive", address: "127.0.0.1:" + outsider.address().port }] });
    let i = 0;
    for (const n of ["Neo", "Trinity", "Smith", "Morpheus", "Tank", "Dozer", "Mouse"]) {
      const cookie = await signup(t.base, n);
      who[n] = { cookie, id: t.app.accounts.getByUsername(n).id, link: await link(t, cookie, String(++i).repeat(32)) };
    }
  });
  after(async () => {
    for (const h of hosts) await h.close().catch(() => {});
    outsider.close();
    await t.close();
  });

  test("off until an admin turns it on: no code is taken, no socket is opened", async () => {
    assert.equal(t.app.siteFlags.isOpen("friendgames"), false);
    assert.equal((await request(t.base, "GET", "/api/site")).json.friendgames.enabled, false);
    const h = await host("Neo"), code = await h.invite();
    assert.equal((await spend("Trinity", code)).status, 404);
    assert.equal((await rawUpgrade(t.port, PATH, { origin: ORIGIN, cookie: who.Trinity.cookie })).status, 404);
    flag(true);
    assert.equal((await spend("Trinity", code)).status, 200, "the code was not spent while it was off");
  });

  test("invited: in, both ways, and the host is told that it is a browser player and who", async () => {
    const h = await host("Neo");
    const ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const j = (await h.events()).find((e) => e.t === "joiner");
    assert.equal(j.web, true);
    assert.equal(j.account.name, "Trinity");
    assert.equal(j.direct, false);
    ws.say("hello host");
    await until(() => h.got.length);
    assert.equal(h.got[0].payload.toString(), "hello host");
    h.send(h.got[0].flow, Buffer.from("hello browser"));
    const m = await ws.next();
    assert.equal(m.subarray(6).toString(), "hello browser");
    assert.ok(m.subarray(0, 6).equals(ws.at), "the page hears the made-up address");
    ws.close();
    await until(() => h.closed.includes(j.flow));
  });

  test("not invited: no code, a wrong code, signed out, another site's page", async () => {
    const h = await host("Neo"), code = await h.invite();
    for (const bad of [undefined, "", "AAAA-BBBB-CCCC", code.slice(0, -1) + (code.endsWith("2") ? "3" : "2"), 5, { a: 1 }, "x".repeat(300)]) assert.equal((await spend("Smith", bad)).status === 404 || (await spend("Smith", bad)).status === 429, true);
    assert.equal((await spend("Mouse", code, { cookie: undefined })).status, 401);
    assert.equal((await spend("Mouse", code, { origin: "https://evil.example" })).status, 403);
    assert.equal((await rawUpgrade(t.port, PATH, { origin: "https://evil.example", cookie: who.Mouse.cookie })).status, 403);
    assert.equal((await rawUpgrade(t.port, PATH, { origin: ORIGIN })).status, 401);
    assert.equal((await spend("Mouse", code)).status, 200, "the code is still good");
  });

  test("a code is used once; a ticket is used once", async () => {
    const h = await host("Neo"), code = await h.invite();
    const tk = await ticket("Morpheus", code);
    assert.equal((await spend("Tank", code)).status, 404);
    const ws = await enter("Morpheus", tk);
    const again = await socket("Morpheus");
    again.send(tk);
    await closedWith(again, 4440);
    ws.say("still in");
    await until(() => h.got.length);
    ws.close();
  });

  test("another account's ticket is refused, and is gone for its owner too", async () => {
    const h = await host("Neo"), tk = await ticket("Tank", await h.invite());
    const thief = await socket("Dozer");
    thief.send(tk);
    await closedWith(thief, 4440);
    const owner = await socket("Tank");
    owner.send(tk);
    await closedWith(owner, 4440);
    assert.equal(h.got.length, 0);
  });

  test("a changed ticket, no ticket, a binary one, a game packet before the ticket", async () => {
    const h = await host("Neo"), tk = await ticket("Dozer", await h.invite());
    const bad = [tk.slice(0, -2) + (tk.endsWith("AA") ? "BB" : "AA"), "", "x", tk + tk, Buffer.from(tk), Buffer.concat([Buffer.from([240, 72, 57, 1, 1, 1]), Buffer.from("early")])];
    for (const b of bad) {
      const ws = await socket("Dozer");
      ws.send(b);
      await closedWith(ws, 4440);
    }
    assert.equal(h.got.length, 0, "nothing passed before a ticket");
  });

  test("a socket that says nothing is closed after five seconds", async () => {
    const ws = await socket("Dozer");
    await until(() => ws.over, 7000);
    assert.equal(ws.over.code, 4440);
  });

  test("an address smuggled in goes nowhere: not to a server of the list, not to the network, not to the host", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const before = outsider.received.length;
    for (const to of ["127.0.0.1:" + outsider.address().port, "127.0.0.1:" + udpPort, "8.8.8.8:53", "255.255.255.255:27015", "192.0.2.1:27010", "0.0.0.0:0"]) ws.send(frame(to, Buffer.from("smuggled")));
    const near = Buffer.from(ws.at);
    near[5] ^= 1;
    ws.send(Buffer.concat([near, Buffer.from("smuggled")]));
    ws.say("real");
    await until(() => h.got.length);
    await sleep(150);
    assert.deepEqual(h.got.map((g) => g.payload.toString()), ["real"]);
    assert.equal(outsider.received.slice(before).filter((r) => r.msg.includes("smuggled")).length, 0);
    ws.close();
  });

  test("the list's relay does not reach a friend's game, and a friend's socket is not the list's relay", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const plain = await openRelay(t.port, who.Trinity.cookie);
    plain.send(Buffer.concat([ws.at, Buffer.from("through the other door")]));
    await sleep(200);
    assert.equal(h.got.length, 0);
    plain.close();
    ws.close();
  });

  test("wrong packets: too short, text, too long, one that looks like a part", async () => {
    const h = await host("Neo");
    let ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    ws.say("");
    ws.say(Buffer.alloc(1449, 1));
    ws.say(Buffer.concat([Buffer.from([0xf7, 0xff, 0xff, 0xff, 0, 1, 0, 2]), Buffer.alloc(20)]));
    ws.say("fine");
    await until(() => h.got.length);
    assert.deepEqual(h.got.map((g) => g.payload.toString()), ["fine"]);
    ws.send(Buffer.from([1, 2, 3]));
    await closedWith(ws, 1007);
    ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    ws.send("text");
    await closedWith(ws, 1003);
  });

  test("the host kicks: the browser is out at once, and its ticket is no way back", async () => {
    const h = await host("Neo"), tk = await ticket("Trinity", await h.invite()), ws = await enter("Trinity", tk);
    const j = (await h.events()).find((e) => e.t === "joiner");
    assert.equal((await h.call("/v1/host/revoke", { flow: j.flow })).json.revoked, 1);
    await closedWith(ws, 4442);
    const back = await socket("Trinity");
    back.send(tk);
    await closedWith(back, 4440);
  });

  test("the host takes back everything, or one invite: a ticket that waits opens nothing", async () => {
    const h = await host("Neo");
    for (const what of ["all", "invite"]) {
      const inv = (await h.call("/v1/host/invite", { label: "friend", uses: 2 })).json, tk = await ticket("Trinity", inv.code);
      const n = (await h.call("/v1/host/revoke", what === "all" ? { all: true } : { invite: inv.id })).json.revoked;
      assert.ok(n >= 2, "the invite and the ticket: " + n);
      const ws = await socket("Trinity");
      ws.send(tk);
      await closedWith(ws, 4440);
      assert.equal((await spend("Trinity", inv.code)).status, 404);
    }
  });

  test("kicked: a code with uses left does not help, a new invite does; nobody else is touched", async () => {
    const h = await host("Neo"), inv = (await h.call("/v1/host/invite", { label: "friend", uses: 3 })).json;
    const ws = await enter("Trinity", await ticket("Trinity", inv.code));
    const j = (await h.events()).find((e) => e.t === "joiner");
    await h.call("/v1/host/revoke", { flow: j.flow });
    await closedWith(ws, 4442);
    const r = await spend("Trinity", inv.code);
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "kicked");
    (await enter("Smith", await ticket("Smith", inv.code))).close();
    (await enter("Trinity", await ticket("Trinity", await h.invite()))).close();
  });

  test("banned: no invite of that host helps until they lift it", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const j = (await h.events()).find((e) => e.t === "joiner");
    await h.call("/v1/host/revoke", { flow: j.flow, why: "ban", minutes: 0 });
    await closedWith(ws, 4442);
    const code = await h.invite();
    assert.equal((await spend("Trinity", code)).json.error, "banned");
    const other = await host("Morpheus");
    (await enter("Trinity", await ticket("Trinity", await other.invite()))).close();
    assert.deepEqual((await h.call("/v1/host/unban", {})).json.out, [{ name: "Trinity", ban: true, minutes: 0 }]);
    assert.equal((await h.call("/v1/host/unban", { name: "nobody" })).json.unbarred, 0);
    assert.equal((await h.call("/v1/host/unban", { name: "trinity" })).json.unbarred, 1);
    (await enter("Trinity", await ticket("Trinity", code))).close();
  });

  test("the page is quicker than the host's word: a kick or ban that comes after the line is gone still counts", async () => {
    const h = await host("Neo"), code = await h.invite({ uses: 2 }), ws = await enter("Trinity", await ticket("Trinity", code));
    const j = (await h.events()).find((e) => e.t === "joiner");
    ws.close();
    await until(() => h.closed.includes(j.flow));
    assert.equal((await h.call("/v1/host/revoke", { flow: j.flow, why: "kick" })).json.revoked, 1);
    assert.equal((await spend("Trinity", code)).json.error, "kicked");
  });

  test("the page is back before the host's word: a kick or ban still puts that player out, whichever way they came again", async () => {
    for (const why of ["kick", "ban"]) for (const how of ["again after the line was gone", "in a second tab"]) {
      const h = await host("Neo"), code = await h.invite({ uses: 5 }), one = await enter("Trinity", await ticket("Trinity", code));
      const j = (await h.events()).find((e) => e.t === "joiner");
      if (how !== "in a second tab") { one.close(); await until(() => h.closed.includes(j.flow)); }
      const two = await enter("Trinity", await ticket("Trinity", code));
      assert.equal((await h.call("/v1/host/revoke", { flow: j.flow, why, minutes: 5 })).json.revoked >= 1, true, why + ", " + how);
      await closedWith(two, 4442);
      assert.equal((await spend("Trinity", code)).json.error, why === "ban" ? "banned" : "kicked", why + ", " + how);
      assert.equal((await h.call("/v1/host/revoke", { flow: 12345, why })).json.revoked, 0, "a number nobody had");
      await h.call("/v1/host/unban", { name: "*" });
    }
  });

  test("an invite taken back while its player is in: they play on, and once out they are out", async () => {
    const h = await host("Neo"), code = await h.invite(), ws = await enter("Trinity", await ticket("Trinity", code));
    const j = (await h.events()).find((e) => e.t === "joiner");
    await h.call("/v1/host/revoke", { invite: j.invite });
    ws.say("still here");
    await until(() => h.got.some((g) => g.payload.toString() === "still here"));
    ws.close();
    await until(() => h.closed.includes(j.flow));
    assert.equal((await spend("Trinity", code)).status, 404);
  });

  test("lost the line: the spent code lets that player in again, and nobody else", async () => {
    const h = await host("Neo"), code = await h.invite();
    const ws = await enter("Trinity", await ticket("Trinity", code));
    const j = (await h.events()).find((e) => e.t === "joiner");
    ws.close();
    await until(() => h.closed.includes(j.flow));
    assert.equal((await spend("Smith", code)).status, 404);
    const back = await enter("Trinity", await ticket("Trinity", code));
    assert.equal((await spend("Smith", code)).status, 404);
    // the host takes the invite back: then not
    const n = (await h.events()).filter((e) => e.t === "joiner").pop();
    back.close();
    await until(() => h.closed.includes(n.flow));
    await h.call("/v1/host/revoke", { invite: n.invite });
    assert.equal((await spend("Trinity", code)).status, 404);
  });

  test("one host's word does not touch a ticket to another host's game", async () => {
    const h = await host("Neo"), other = await host("Morpheus");
    const ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const j = (await h.events()).find((e) => e.t === "joiner");
    const tk = await ticket("Trinity", await other.invite());
    await h.call("/v1/host/revoke", { flow: j.flow, why: "ban", minutes: 5 });
    await closedWith(ws, 4442);
    (await enter("Trinity", tk)).close();
    await h.call("/v1/host/unban", { name: "*" });
  });

  test("moderators and admins: no ticket, no socket, and out at once when a player becomes one", async () => {
    const h = await host("Neo"), code = await h.invite();
    for (const role of ["moderator", "admin"]) {
      t.app.accounts.setRole(who.Tank.id, role);
      const r = await spend("Tank", code);
      assert.equal(r.status, 403);
      assert.equal(r.json.error, "staff");
      assert.equal((await rawUpgrade(t.port, PATH, { origin: ORIGIN, cookie: who.Tank.cookie })).status, 403);
    }
    t.app.accounts.setRole(who.Tank.id, "user");
    const ws = await enter("Tank", await ticket("Tank", code)), waiting = await ticket("Tank", await h.invite());
    t.app.accounts.setRole(who.Tank.id, "moderator");
    await closedWith(ws, 4448);
    t.app.accounts.setRole(who.Tank.id, "user");
    const late = await socket("Tank");
    late.send(waiting);
    await closedWith(late, 4440);
  });

  test("a host that takes no browser players: refused, the code not spent; turned off, everybody is out", async () => {
    const h = await host("Neo", { web: false }), code = await h.invite();
    const r = await spend("Trinity", code);
    assert.equal(r.status, 403);
    assert.equal(r.json.error, "no_browsers");
    assert.equal((await h.call("/v1/host/web", { allow: true })).json.web, true);
    const ws = await enter("Trinity", await ticket("Trinity", code));
    const waiting = await ticket("Smith", await h.invite());
    await h.call("/v1/host/web", { allow: false });
    await closedWith(ws, 4443);
    const late = await socket("Smith");
    late.send(waiting);
    await closedWith(late, 4440);
  });

  test("a host that says nothing about browser players takes none", async () => {
    const o = await request(t.base, "POST", "/api/p2p/v1/host/open", { origin: null, headers: { Authorization: "Bearer " + who.Neo.link }, body: { v: 1, name: "old" } });
    const code = (await signed(t, o.json, "/v1/host/invite", { label: "x" })).json.code;
    assert.equal((await spend("Trinity", code)).status, 403);
    await signed(t, o.json, "/v1/host/close", {});
  });

  test("the host quits: the browser is out", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    await h.close();
    await closedWith(ws, 4441);
  });

  test("four browser players at most; the fifth is told, and its code is still good when one leaves", async () => {
    const h = await host("Neo"), four = [];
    for (const n of ["Smith", "Morpheus", "Tank", "Dozer"]) four.push(await enter(n, await ticket(n, await h.invite())));
    const code = await h.invite();
    assert.equal((await spend("Mouse", code)).status, 409);
    four[0].close();
    await until(() => h.closed.length);
    const fifth = await enter("Mouse", await ticket("Mouse", code));
    for (const ws of [...four, fifth]) ws.close();
  });

  test("one place per account: a second way in ends the first", async () => {
    const h = await host("Neo"), a = await enter("Trinity", await ticket("Trinity", await h.invite())), b = await enter("Trinity", await ticket("Trinity", await h.invite()));
    await closedWith(a, 4445);
    b.say("second");
    await until(() => h.got.length);
    b.close();
  });

  test("a flood is held back, the socket is closed, and the desktop players' budget is not touched", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const stop = Date.now() + 8000;
    let sent = 0;
    while (Date.now() < stop && !ws.over) { for (let i = 0; i < 400; i++) { ws.say("flood"); sent++; } await sleep(50); }
    await closedWith(ws, 4429);
    assert.ok(h.got.length < 600 + 300 * 9 && h.got.length < sent / 2, h.got.length + " of " + sent + " passed");
  });

  test("signed out, suspended: out at once", async () => {
    const h = await host("Neo");
    let ws = await enter("Mouse", await ticket("Mouse", await h.invite()));
    t.app.accounts.ban(who.Mouse.id, Math.floor(Date.now() / 1000) + 600, null);
    await closedWith(ws, 4403);
    ws = await enter("Dozer", await ticket("Dozer", await h.invite()));
    const waiting = await ticket("Dozer", await h.invite());
    assert.equal((await request(t.base, "POST", "/api/logout", { cookie: who.Dozer.cookie, body: {} })).status < 300, true);
    await closedWith(ws, 4401);
    who.Dozer.cookie = await signup(t.base, "Dozer2");
    const other = await socket("Dozer");
    other.send(waiting);
    await closedWith(other, 4440);
  });

  test("the switch: turned off, everybody is out within two seconds, desktop flows stay", async () => {
    const h = await host("Neo"), ws = await enter("Trinity", await ticket("Trinity", await h.invite()));
    const code = await h.invite();
    const desk = await request(t.base, "POST", "/api/p2p/v1/join/redeem", { origin: null, body: { code } });
    assert.equal(desk.status, 200);
    flag(false);
    await closedWith(ws, 4446);
    assert.ok(!h.closed.includes(desk.json.flow));
    flag(true);
  });

  test("no address of anybody in what the page and the log read", async () => {
    const text = JSON.stringify(t.logs.filter((l) => /friend|web\./.test(l)));
    assert.doesNotMatch(text, /127\.0\.0\.1/);
    assert.doesNotMatch(text, /[A-Za-z0-9_-]{43}/, "no ticket in the log");
  });
});

describe("tickets by the clock", () => {
  const T0 = 1e12;
  function make() {
    const c = { ms: T0, joined: [], open: true };
    const events = new EventEmitter();
    c.f = createFriendGames({
      config: { relay: { enabled: true, path: "/r", maxDatagram: 4096, maxPendingBytes: 1e6, abuseCloseSeconds: 10, pingSeconds: 30 }, trustProxy: false },
      auth: {}, siteFlags: { isOpen: () => c.open }, events, log: { info() {}, warn() {} }, now: () => c.ms,
    });
    c.f.set({});
    return c;
  }
  const acct = { id: 1, username: "Neo", role: "user" };

  test("a ticket lives " + TICKET_SECONDS + " seconds, a new one ends the old, and the switch ends all", async () => {
    const c = make();
    const mint = () => c.f.mint({ account: acct, tokenHash: "h", pass: "p" });
    const one = mint();
    assert.equal(one.seconds, 30);
    assert.match(one.ticket, /^[A-Za-z0-9_-]{43}$/);
    assert.equal(c.f._spend(one.ticket, 1, "h").pass, "p");
    assert.equal(c.f._spend(one.ticket, 1, "h"), null, "used");
    const two = mint();
    c.ms += TICKET_SECONDS * 1000;
    assert.equal(c.f._spend(two.ticket, 1, "h"), null, "too late");
    const three = mint(), four = mint();
    assert.equal(c.f._spend(three.ticket, 1, "h"), null, "a new one ends the old");
    assert.equal(c.f._spend(four.ticket, 1, "other login"), null);
    for (const role of ["moderator", "admin", undefined]) assert.equal(c.f.mint({ account: { ...acct, role }, tokenHash: "h", pass: "p" }), null, "no ticket for " + role);
    c.open = false;
    assert.equal(mint(), null);
    await c.f.stop();
  });

  test("six tries a minute for an account", async () => {
    const c = make();
    for (let i = 0; i < 6; i++) assert.equal(c.f.tooMany(7), 0);
    assert.ok(c.f.tooMany(7) > 0);
    assert.equal(c.f.tooMany(8), 0);
    await c.f.stop();
  });
});

// The service alone, with a clock of its own: what ends when nobody reports anything.
describe("a browser player's way ends by itself", () => {
  let svc, sock, clock = 0, kept = [];
  const port = { udp: 0 }, SERVER = "198.51.100.1:27015", TRINITY = { id: 2, name: "Trinity" };
  const bans = { load: () => kept, save: (l) => { kept = JSON.parse(JSON.stringify(l)); } };
  before(async () => {
    port.udp = await freeUdpPort();
    svc = createService({ bans, config: { publicUdp: { host: "127.0.0.1", port: port.udp }, bind: { udp: { host: "127.0.0.1", port: port.udp } }, allowPrivatePeers: true }, now: () => Date.now() + clock });
    await svc.start();
    sock = dgram.createSocket("udp4");
    await new Promise((r) => sock.bind(0, "127.0.0.1", r));
  });
  after(async () => { sock.close(); await svc.stop(); });

  const GAME = Buffer.from([1, 0, 0, 0, 9, 9]), QUERY = Buffer.from([0xff, 0xff, 0xff, 0xff, 65]);
  async function rig(who = TRINITY) {
    const o = svc.openServer(SERVER, { id: 1, name: "Neo" }, { web: true });
    const key = Buffer.from(o.key, "hex"), got = [], seq = new Map();
    const send = (type, flow, payload, k) => { const n = (seq.get(flow) || 0) + 1; seq.set(flow, n); sock.send(encode({ type, flags: F_HOST, flow, seq: n, payload }, k), port.udp, "127.0.0.1"); };
    send(T.HELLO, o.flow, helloPayload(crypto.randomBytes(8)), key);
    let ended = null;
    const f = svc.webJoin(svc.webOf(SERVER, who.id).pass, { account: who }, { data: (p) => got.push(p), closed: (why) => { ended = why; } });
    assert.ok(f.flow, JSON.stringify(f));
    const game = async (payload) => { const n = got.length; send(T.DATA, f.flow, payload, hostFlowKey(key, f.flow)); await until(() => got.length > n); };
    const pass = (seconds) => { clock += seconds * 1000; send(T.HELLO, o.flow, helloPayload(crypto.randomBytes(8)), key); };
    return { f, game, pass, send: (payload) => send(T.DATA, f.flow, payload, hostFlowKey(key, f.flow)), ended: () => ended };
  }

  test("a game that threw the player out and reported nothing: over after 60 seconds, however busy the page is", async () => {
    const r = await rig();
    assert.equal(svc.webHas(SERVER, 2), true);
    assert.equal(svc.webHas(SERVER, 1), false);
    // in play: both talk, for minutes
    for (let i = 0; i < 6; i++) { r.pass(40); r.f.send(GAME); await r.game(GAME); svc.sweep(); }
    assert.equal(r.ended(), null);
    // out: the page goes on sending, and the game only answers its questions
    r.pass(40); r.f.send(GAME); await r.game(QUERY); svc.sweep();
    assert.equal(r.ended(), null);
    r.pass(25); r.f.send(GAME); await r.game(QUERY); svc.sweep();
    assert.equal(r.ended(), "idle");
    assert.equal(svc.webHas(SERVER, 2), false);
    assert.equal(r.f.send(GAME), false);
  });

  test("a page that is gone without a word: over after 60 seconds", async () => {
    const r = await rig();
    r.pass(40); await r.game(GAME); svc.sweep();
    assert.equal(r.ended(), null);
    r.pass(25); await r.game(GAME); svc.sweep();
    assert.equal(r.ended(), "idle");
  });

  test("the game's end of the relay closes, and with it the way", async () => {
    const r = await rig();
    svc.closeServer(SERVER);
    assert.ok(r.ended());
    assert.equal(svc.webHas(SERVER, 2), false);
  });

  test("the game's long answers to questions, split or in parts, are no sign that the player is in it", async () => {
    for (const mark of [-2, -9]) {
      const r = await rig(), answer = Buffer.alloc(900, 7);
      answer.writeInt32LE(mark, 0);
      for (let i = 0; i < 3; i++) { r.pass(25); r.f.send(GAME); r.send(answer); await sleep(30); svc.sweep(); }
      assert.equal(r.ended(), "idle", "mark " + mark);
      svc.closeServer(SERVER);
    }
  });

  test("lost the line: back within five minutes and not later; out by a kick: not back", async () => {
    let r = await rig();
    r.f.close();
    assert.equal(svc.webBack(SERVER, 2), true);
    r.pass(299); await sleep(30); svc.sweep();
    assert.equal(svc.webBack(SERVER, 2), true);
    r.pass(2); await sleep(30);
    assert.equal(svc.webBack(SERVER, 2), false);
    svc.closeServer(SERVER);
    r = await rig();
    r.pass(10); await sleep(30);
    assert.deepEqual(svc.webGone(SERVER, r.f.flow, { why: "kick" }), { account: 2, ended: 1 });
    assert.equal(r.ended(), "kicked");
    assert.equal(svc.webBack(SERVER, 2), false);
    assert.deepEqual(svc.webOf(SERVER, 2), { ok: false, error: "kicked" });
    assert.equal(svc.joinServer(SERVER, TRINITY, "Trinity"), null, "nor with the downloaded game");
    assert.equal(svc.webOf(SERVER, 3).ok, true, "nobody else is out");
    r.pass(301); await sleep(30);
    assert.deepEqual(svc.webOf(SERVER, 2).error, undefined, "five minutes later");
  });

  test("kicked, and taken along again by the leader: in; banned: not", async () => {
    let r = await rig();
    svc.webGone(SERVER, r.f.flow, { why: "kick" });
    svc.pardon(1, 2);
    assert.equal(svc.webOf(SERVER, 2).ok, true);
    r = await rig();
    svc.webGone(SERVER, r.f.flow, { why: "ban", minutes: 30 });
    assert.equal(r.ended(), "kicked");
    svc.pardon(1, 2);
    svc.webGone(SERVER, r.f.flow, { why: "kick" });
    assert.equal(svc.webOf(SERVER, 2).error, "banned", "a kick does not shorten it");
    r.pass(29 * 60);
    assert.equal(svc.barred(SERVER, 2), "banned");
    r.pass(61);
    assert.equal(svc.barred(SERVER, 2), "");
  });

  test("a ban is of the host, not of the session, and outlives this program", async () => {
    const r = await rig();
    svc.webGone(SERVER, r.f.flow, { why: "ban", minutes: 0 });
    svc.closeServer(SERVER);
    svc.openServer(SERVER, { id: 1, name: "Neo" }, { web: true });
    assert.equal(svc.barred(SERVER, 2), "banned");
    assert.deepEqual(kept, [[1, 2, 0, "Trinity"]]);
    const later = createService({ bans, config: { publicUdp: { host: "127.0.0.1", port: port.udp }, allowPrivatePeers: true } });
    later.openServer(SERVER, { id: 1, name: "Neo" }, { web: true });
    assert.equal(later.barred(SERVER, 2), "banned");
    later.closeServer(SERVER);
    svc.forgetAccount(2);
    assert.deepEqual(kept, []);
    assert.equal(svc.barred(SERVER, 2), "");
  });

  test("a game's word about somebody who was never in it does nothing", async () => {
    const first = await rig();
    // a flow nobody has, and the flow of somebody in another game
    for (const no of [first.f.flow ^ 1, 0, -1, NaN]) assert.deepEqual(svc.webGone(SERVER, no, { why: "ban", minutes: 0 }), { account: null, ended: 0 });
    const OTHER = "198.51.100.9:27015";
    svc.openServer(OTHER, { id: 7, name: "Cypher" }, { web: true });
    assert.deepEqual(svc.webGone(OTHER, first.f.flow, { why: "ban", minutes: 0 }), { account: null, ended: 0 });
    svc.closeServer(OTHER);
    assert.equal(first.ended(), null);
    assert.equal(svc.barred(SERVER, 2), "");
    assert.deepEqual(kept, []);
    // who was in it is remembered for five minutes, also by the downloaded game's way
    const r = await rig();
    r.f.close();
    r.pass(290); await sleep(30);
    svc.webGone(SERVER, r.f.flow, { why: "ban", minutes: 5 });
    assert.equal(svc.barred(SERVER, 2), "banned");
    svc.forgetAccount(2);
    const tank = svc.joinServer(SERVER, { id: 4, name: "Tank" }, "Tank");
    assert.deepEqual(svc.webGone(SERVER, tank.flow, { why: "left" }), { account: 4, ended: 0 }, "a leave ends no desktop flow");
    svc.webGone(SERVER, tank.flow, { why: "kick" });
    assert.equal(svc.barred(SERVER, 4), "kicked");
    svc.pardon(1, null);
    const later = await rig();
    later.f.close();
    later.pass(302); await sleep(30);
    svc.webGone(SERVER, later.f.flow, { why: "ban", minutes: 5 });
    assert.equal(svc.barred(SERVER, 2), "", "too late");
  });

  test("the list of who is out: kicks make room for bans, and one bad line of the file loses only itself", async () => {
    const make = (load) => { const o = { saved: null, logs: [] }; o.svc = createService({ bans: { load, save: (l) => { o.saved = l; } }, log: (e, f) => o.logs.push(e), config: { publicUdp: { host: "127.0.0.1", port: port.udp }, allowPrivatePeers: true, limits: { bansPerHost: 5, webFlowsPerSession: 50 } } }); o.svc.openServer(SERVER, { id: 1, name: "Neo" }, { web: true }); return o; };
    const o = make(() => []);
    const come = (id, why, minutes = 0) => { const f = o.svc.webJoin(o.svc.webOf(SERVER, id).pass, { account: { id, name: "p" + id } }, { data() {}, closed() {} }); o.svc.webGone(SERVER, f.flow, { why, minutes }); };
    come(2, "ban");
    for (let i = 10; i < 30; i++) come(i, "kick");
    assert.equal(o.svc.barred(SERVER, 2), "banned");
    assert.equal(o.svc.barred(SERVER, 29), "kicked", "the newest");
    for (let i = 40; i < 44; i++) come(i, "ban");
    come(50, "kick");
    assert.equal(o.svc.barred(SERVER, 2), "banned", "five bans, and a kick more");
    o.svc.closeServer(SERVER);
    const b = make(() => [[1, 2, 0, "Trinity"], null, "x", [1], ["1", 3, 0, "s"], [1, 4, "soon", "t"], [1, 5, 0, "Tank"]]);
    assert.equal(b.svc.barred(SERVER, 2), "banned");
    assert.equal(b.svc.barred(SERVER, 5), "banned");
    assert.equal(b.svc.barred(SERVER, 4), "");
    b.svc.closeServer(SERVER);
    // a list that cannot be had is not written over
    const c = make(() => { throw new Error("no such disk"); });
    const cf = c.svc.webJoin(c.svc.webOf(SERVER, 2).pass, { account: TRINITY }, { data() {}, closed() {} });
    c.svc.webGone(SERVER, cf.flow, { why: "ban" });
    assert.equal(c.svc.barred(SERVER, 2), "banned");
    assert.equal(c.saved, null);
    c.svc.closeServer(SERVER);
  });

  test("a report that somebody left does not end the way they came back on", async () => {
    let r = await rig();
    const before = r.f.flow;
    r.f.close();
    r = await rig();
    assert.equal(svc.webGone(SERVER, before, { why: "left" }).ended, 0);
    assert.equal(r.ended(), null);
    assert.equal(svc.webGone(SERVER, r.f.flow, { why: "left" }).ended, 1);
    assert.equal(r.ended(), "left");
  });

  test("a kick is about who came on that flow, whatever id they carry in the game: the player whose id it is stays", async () => {
    const r = await rig(); // Trinity, by browser
    const thief = svc.joinServer(SERVER, { id: 5, name: "Cypher" }, "Cypher"); // carries her id in the game
    assert.deepEqual(svc.webGone(SERVER, thief.flow, { why: "ban", minutes: 0 }), { account: 5, ended: 1 });
    assert.equal(r.ended(), null);
    assert.equal(svc.barred(SERVER, 2), "");
    assert.equal(svc.barred(SERVER, 5), "banned");
    // no way to name her by an account or a number that is not a flow
    for (const no of [TRINITY, 2, "2", undefined, null]) assert.deepEqual(svc.webGone(SERVER, no, { why: "ban", minutes: 0 }), { account: null, ended: 0 });
    svc.forgetAccount(5);
  });

  test("a flow's number makes an address and a port, never port 0", async () => {
    for (let i = 0; i < 3; i++) { const r = await rig(); assert.ok(r.f.flow > 0 && r.f.flow <= 0xffffffff && (r.f.flow & 0xffff) !== 0); r.f.close(); }
  });

  test("the browser players' share of the day, and one guest's of it: closed with the reason when it is used", async () => {
    const small = createService({ config: { publicUdp: { host: "127.0.0.1", port: port.udp }, allowPrivatePeers: true, limits: { relayBytesPerAccountPerDay: 160000 } } });
    small.openServer(SERVER, { id: 1, name: "Neo" }, { web: true }); // a quarter for browser players: 40000, a quarter of it for one: 10000
    const come = (id) => { const o = { why: null }; o.f = small.webJoin(small.webOf(SERVER, id).pass, { account: { id, name: "p" + id } }, { data() {}, closed: (why) => { o.why = why; } }); return o; };
    const fill = (o, n) => { for (let i = 0; i < n && !o.why; i++) o.f.send(Buffer.alloc(1000, 1)); };
    const a = come(2), b = come(3);
    fill(a, 10);
    assert.equal(a.why, null);
    fill(a, 1);
    assert.equal(a.why, "day-cap");
    assert.equal(small.webOf(SERVER, 2).error, "day-cap");
    fill(b, 5);
    assert.equal(b.why, null, "the others go on");
    fill(b, 6);
    for (const id of [4, 5]) fill(come(id), 11);
    assert.equal(small.webOf(SERVER, 6).error, "day-cap", "the whole share is used");
    small.closeServer(SERVER);
  });
});
