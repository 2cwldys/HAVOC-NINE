// Squads: a leader's character and up to seven others, on every central server (modules/presence/arpsquads.js).

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup } from "./helpers.js";
import { app, call, report, player, pidOf, clientIdFor, A, B, DEV1 } from "./arp-helpers.js";

const DEV = { Neo: DEV1, Trinity: "22".repeat(16), Smith: "33".repeat(16), Morpheus: "44".repeat(16) };

describe("central squads", () => {
  let t;
  const id = (name, server) => clientIdFor(pidOf(t, name), server);
  const on = (server, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])));
  const claim = (name, server) => call(t, "arp/claim", server, { id: id(name, server), slot: 1 });
  const release = (name, server) => call(t, "arp/release", server, { id: id(name, server), slot: 1 });
  const sq = (name, route = "", more = {}, server = A) => call(t, "arp/squad" + route, server, { id: id(name, server), slot: 1, ...more });
  const who = {};
  const refused = (r, status, error) => {
    assert.equal(r.status, status, r.text);
    assert.equal(r.json.error, error);
  };
  const names = (r) => r.json.squad.members.map((m) => m[1] + "@" + m[2]);

  before(async () => {
    t = await app();
    for (const n of Object.keys(DEV)) await signup(t.base, n);
    await on(A, ...Object.keys(DEV));
    await on(B);
    for (const n of Object.keys(DEV)) {
      const r = await call(t, "arp/create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
      who[n] = (await claim(n, A)).json.member;
    }
  });
  after(async () => {
    await t.close();
  });

  test("nobody is in a squad at first; a character joins a leader who is here, and the squad is made", async () => {
    assert.equal((await sq("Neo")).json.squad, null);
    refused(await sq("Neo", "/join", { leader: who.Neo }), 409, "self");
    refused(await sq("Trinity", "/join", { leader: "c999999" }), 404, "no_member");
    refused(await sq("Trinity", "/join", { leader: "x1" }), 404, "no_member");
    const r = await sq("Trinity", "/join", { leader: who.Neo });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.squad.leader, who.Neo);
    assert.deepEqual(names(r), ["Neo One@here", "Trinity One@here"]);
    // the same again changes nothing
    assert.deepEqual(names(await sq("Trinity", "/join", { leader: who.Neo })), ["Neo One@here", "Trinity One@here"]);
    assert.deepEqual((await sq("Neo")).json.squad, r.json.squad);
  });

  test("one squad each; a member leads no other squad; where each one is", async () => {
    refused(await sq("Smith", "/join", { leader: who.Trinity }), 409, "not_leader");
    assert.equal((await sq("Smith", "/join", { leader: who.Neo })).status, 200);
    refused(await sq("Smith", "/join", { leader: who.Morpheus }), 409, "in_squad");
    // Trinity plays on the other server now, Morpheus is still here, nobody holds Smith
    await release("Trinity", A);
    await on(B, "Trinity");
    assert.equal((await claim("Trinity", B)).status, 200);
    await release("Smith", A);
    assert.deepEqual(names(await sq("Neo")), ["Neo One@here", "Trinity One@Port", "Smith One@"]);
    // a leader who is not here cannot be joined from here
    refused(await sq("Morpheus", "/join", { leader: who.Trinity }), 409, "not_here");
  });

  test("full at eight; only the leader sends a member away or hands the lead on", async () => {
    const db = t.app.db;
    const squad = db.prepare("SELECT squad_id FROM arp_squad_members WHERE character_id = ?").get(Number(who.Neo.slice(1))).squad_id;
    const acc = db.prepare("SELECT account_id FROM arp_characters WHERE id = ?").get(Number(who.Neo.slice(1))).account_id;
    const extra = [];
    for (let slot = 2; slot <= 6; slot++) {
      const r = db.prepare("INSERT INTO arp_characters (account_id, slot, name, created_at, updated_at) VALUES (?, ?, ?, 1, 1)").run(acc, slot, "Extra " + slot);
      extra.push(Number(r.lastInsertRowid));
      db.prepare("INSERT INTO arp_squad_members (character_id, squad_id, at) VALUES (?, ?, ?)").run(Number(r.lastInsertRowid), squad, 2);
    }
    refused(await sq("Morpheus", "/join", { leader: who.Neo }), 409, "full");
    refused(await sq("Morpheus", "/kick", { member: who.Neo }), 403, "not_leader");
    refused(await sq("Neo", "/kick", { member: who.Morpheus }), 404, "not_member");
    refused(await sq("Neo", "/kick", { member: who.Neo }), 404, "not_member");
    // a member who is logged off can be sent away
    const r = await sq("Neo", "/kick", { member: "c" + extra[0] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.squad.members.length, 7);
    assert.equal((await sq("Morpheus", "/join", { leader: who.Neo })).status, 200);
    for (const c of extra.slice(1)) assert.equal((await sq("Neo", "/kick", { member: "c" + c })).status, 200);
    assert.deepEqual(names(await sq("Neo")), ["Neo One@here", "Trinity One@Port", "Smith One@", "Morpheus One@here"]);
  });

  test("the lead goes on: handed over, or to the oldest member when the leader leaves; a squad of one is no more", async () => {
    let r = await sq("Neo", "/lead", { member: who.Morpheus });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.squad.leader, who.Morpheus);
    refused(await sq("Neo", "/lead", { member: who.Neo }), 403, "not_leader");
    // the leader leaves: Neo, the member of longest standing, leads again
    assert.equal((await sq("Morpheus", "/leave")).json.squad, null);
    assert.equal((await sq("Morpheus")).json.squad, null);
    r = await sq("Neo");
    assert.equal(r.json.squad.leader, who.Neo);
    assert.deepEqual(names(r), ["Neo One@here", "Trinity One@Port", "Smith One@"]);
    // Trinity leaves from the other server, Smith is sent away: Neo alone has no squad
    assert.equal((await sq("Trinity", "/leave", {}, B)).status, 200);
    assert.equal((await sq("Neo", "/kick", { member: who.Smith })).json.squad, null);
    assert.equal((await sq("Neo")).json.squad, null);
    assert.equal(t.app.db.prepare("SELECT COUNT(*) AS n FROM arp_squads").get().n, 0);
    // leaving when in none is no error
    assert.equal((await sq("Neo", "/leave")).status, 200);
  });

  test("a character gone for good (a CK) leaves its squad: as leader, the member of longest standing leads on; one left ends it", async () => {
    await on(A, "Neo", "Smith", "Morpheus");
    assert.equal((await claim("Smith", A)).status, 200);
    assert.equal((await sq("Neo", "/join", { leader: who.Morpheus })).status, 200);
    assert.equal((await sq("Smith", "/join", { leader: who.Morpheus })).status, 200);
    const db = t.app.db;
    const gone = (member) => db.prepare("DELETE FROM arp_characters WHERE id = ?").run(Number(member.slice(1)));
    gone(who.Morpheus);
    let r = await sq("Neo");
    assert.equal(r.json.squad.leader, who.Neo);
    assert.deepEqual(names(r), ["Neo One@here", "Smith One@here"]);
    gone(who.Neo);
    assert.equal((await sq("Smith")).json.squad, null);
    assert.equal(db.prepare("SELECT COUNT(*) AS n FROM arp_squads").get().n, 0);
    assert.equal(db.prepare("SELECT COUNT(*) AS n FROM arp_squad_members").get().n, 0);
  });
});
