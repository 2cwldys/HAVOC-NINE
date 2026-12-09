// Accounts barred from the Republic or the Insurrection (modules/presence/arpbars.js): who may change the list, what the
// servers are told with a claim and a renew, and that every change is in the logs.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { A, B, DEV1, app, call as signed, report, player, pidOf, clientIdFor } from "./arp-helpers.js";

const DEV = { Neo: DEV1, Trinity: "22".repeat(16) };

describe("faction bars", () => {
  let t;
  let admin;
  let one;
  let two;
  const id = (name, server = A) => clientIdFor(pidOf(t, name), server);
  const here = (server, ...names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])));
  const call = (route, server, fields = {}) => signed(t, "arp/" + route, server, fields);
  const site = (method, path = "", body, cookie = admin) => request(t.base, method, "/api/presence/arp/bars" + path, { cookie, body });
  const renewed = async (server = A) => {
    const r = await call("renew", server);
    assert.equal(r.status, 200, r.text);
    return r.json.bars;
  };
  const at = (seconds) => new Date((t.sec() + seconds) * 1000).toISOString();

  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    for (const n of Object.keys(DEV)) await signup(t.base, n);
    await here(A, "Neo", "Trinity");
    for (const [n, slot, name] of [["Neo", 1, "Neo One"], ["Neo", 2, "Neo Two"], ["Trinity", 1, "Trin"]]) {
      assert.equal((await call("create", A, { id: id(n), slot, name })).status, 200);
    }
  });
  after(() => t.close());

  test("only a site admin reads and changes them", async () => {
    const player1 = await signup(t.base, "Cypher");
    const moderator = await signup(t.base, "Tank");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Tank").id, "moderator");
    for (const cookie of [null, player1, moderator]) {
      for (const [m, p, b] of [["GET", ""], ["PUT", "/Neo/republic", { reason: "x" }], ["DELETE", "/Neo/republic", { username: "Neo" }]]) {
        const r = await site(m, p, b, cookie);
        assert.ok(r.status === 401 || r.status === 403, m + " " + r.status);
      }
    }
    assert.deepEqual((await site("GET")).json.bars, []);
  });

  test("nobody barred: the servers get an empty list", async () => {
    let r = await call("claim", A, { id: id("Neo"), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(r.json.bars, []);
    one = r.json.member;
    r = await call("claim", A, { id: id("Trinity"), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.deepEqual(await renewed(), []);
  });

  test("what is no bar is refused", async () => {
    for (const [path, body, status, error] of [
      ["/Nobody/republic", { reason: "x" }, 404, "not_found"],
      ["/Neo/proletarians", { reason: "x" }, 400, "bad_side"],
      ["/Neo/constructor", { reason: "x" }, 400, "bad_side"],
      ["/Neo/republic", {}, 400, "bad_reason"],
      ["/Neo/republic", { reason: " \n " }, 400, "bad_reason"],
      ["/Neo/republic", { reason: 5 }, 400, "bad_reason"],
      ["/Neo/republic", { reason: "x".repeat(101) }, 400, "bad_reason"],
      ["/Neo/republic", { reason: "x", until: "soon" }, 400, "bad_until"],
      ["/Neo/republic", { reason: "x", until: 5 }, 400, "bad_until"],
      ["/Neo/republic", { reason: "x", until: at(-60) }, 400, "bad_until"],
    ]) {
      const r = await site("PUT", path, body);
      assert.equal(r.status, status, path + " " + JSON.stringify(body) + " " + r.text);
      assert.equal(r.json.error, error);
    }
    assert.deepEqual((await site("GET")).json.bars, []);
  });

  test("a bar is told with the next renew, and with a claim of any character of the account on any server", async () => {
    let r = await site("PUT", "/neo/Republic", { reason: "Sold  the keys\nof the bank" });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.added, true);
    assert.deepEqual({ ...r.json.entry, at: null }, { username: "Neo", side: "republic", reason: "Sold the keys of the bank", until: null, on: true, by: "Oracle", at: null });
    assert.deepEqual(await renewed(), [[one, 1, "Sold the keys of the bank", ""]], "Neo's alone, not Trinity's");
    assert.equal((await call("release", A, { id: id("Neo"), slot: 1 })).status, 200);
    assert.deepEqual(await renewed(), [], "he does not play there");
    await here(B, "Neo");
    r = await call("claim", B, { id: id("Neo", B), slot: 2 });
    assert.equal(r.status, 200, r.text);
    two = r.json.member;
    assert.notEqual(two, one);
    assert.deepEqual(r.json.bars, [[two, 1, "Sold the keys of the bank", ""]]);
  });

  test("the other side has a bar of its own, and one with an end is over by itself", async () => {
    const until = at(3600);
    let r = await site("PUT", "/Neo/insurrection", { reason: "A spy", until });
    assert.equal(r.status, 200, r.text);
    const text = until.slice(0, 16).replace("T", " ") + " UTC";
    assert.deepEqual(await renewed(B), [[two, 1, "Sold the keys of the bank", ""], [two, 2, "A spy", text]]);
    for (let i = 0; i < 36; i++) { // the lease is kept as a server keeps it
      t.advance(100);
      await here(B, "Neo");
      await renewed(B);
    }
    assert.deepEqual(await renewed(B), [[two, 1, "Sold the keys of the bank", ""]]);
    r = await site("GET");
    assert.deepEqual(r.json.bars.map((b) => [b.username, b.side, b.on]), [["Neo", "republic", true], ["Neo", "insurrection", false]], "it stays on the list");
    r = await site("PUT", "/Neo/insurrection", { reason: "Still a spy" });
    assert.equal(r.json.error, "bad_until", "a change of one that is over needs a new end");
    r = await site("PUT", "/Neo/insurrection", { until: null });
    assert.equal(r.json.entry.reason, "A spy", "what a change does not name stays");
    assert.equal(r.json.entry.on, true);
  });

  test("the same again changes nothing", async () => {
    const r = await site("PUT", "/Neo/insurrection", { reason: "A spy", until: null });
    assert.equal(r.json.changed, false);
    assert.equal(r.json.added, false);
  });

  test("a removal needs the name typed again, and counts with the next renew", async () => {
    let r = await site("DELETE", "/Neo/republic", { username: "Trinity" });
    assert.equal(r.status, 400);
    assert.equal(r.json.error, "confirm");
    assert.equal((await renewed(B)).length, 2);
    for (const side of ["republic", "insurrection"]) {
      r = await site("DELETE", "/Neo/" + side, { username: "neo" });
      assert.equal(r.status, 200, r.text);
    }
    assert.deepEqual(await renewed(B), []);
    assert.equal((await site("DELETE", "/Neo/republic", { username: "Neo" })).status, 404);
  });

  test("every change is in the account's log and in the audit log, with before and after", async () => {
    const log = (await request(t.base, "GET", "/api/presence/arp/log?account=Neo&action=admin_edit", { cookie: admin })).json.log.reverse();
    assert.deepEqual(log.map((l) => [l.detail.by, l.detail.what, l.detail.username, l.detail.side]), [
      ["Oracle", "bar add", "Neo", "republic"], ["Oracle", "bar add", "Neo", "insurrection"], ["Oracle", "bar change", "Neo", "insurrection"],
      ["Oracle", "bar remove", "Neo", "republic"], ["Oracle", "bar remove", "Neo", "insurrection"]]);
    assert.equal(log[0].detail.before, null);
    assert.deepEqual(log[0].detail.after, { reason: "Sold the keys of the bank", until: null });
    assert.equal(log[2].detail.before.reason, "A spy");
    assert.ok(log[2].detail.before.until && log[2].detail.after.until === null);
    assert.equal(log[3].detail.after, null);
    const audit = t.app.db.prepare("SELECT action, target_name, actor_name FROM audit_log WHERE action LIKE 'arp.bar.%' ORDER BY id").all();
    assert.deepEqual(audit.map((a) => [a.action, a.target_name, a.actor_name]), ["add", "add", "change", "remove", "remove"].map((x) => ["arp.bar." + x, "Neo", "Oracle"]));
  });

  test("a deleted account takes its bars with it", async () => {
    assert.equal((await site("PUT", "/Trinity/republic", { reason: "x" })).status, 200);
    t.app.db.prepare("DELETE FROM accounts WHERE username = 'Trinity'").run();
    assert.deepEqual((await site("GET")).json.bars, []);
  });
});
