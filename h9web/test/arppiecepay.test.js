// The cap of pay by work (piecepayCap, arpsettings.js): set once on central, sent with the claim and every renew to the servers,
// whose ARP_H9Central puts it into arp_h9_piecepay_cap; and the character's "piecepay" in data ("<period> <dollars>", what it
// earned by work in this payday's time), kept as any other key of data, so that another server goes on counting from it.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { request, signup } from "./helpers.js";
import { DEV1, A, B, pidOf, clientIdFor, app, call, report, player } from "./arp-helpers.js";
import { ARP_DEFAULTS, arpSettings } from "../modules/presence/arp.js";
import { ARP_RANGES } from "../modules/presence/arpsettings.js";

describe("the cap of pay by work", () => {
  let t;
  let admin;
  const id = (server) => clientIdFor(pidOf(t, "Neo"), server);
  const set = (settings) => request(t.base, "PUT", "/api/presence/arp/settings", { cookie: admin, body: { settings } });
  before(async () => {
    t = await app();
    admin = await signup(t.base, "Oracle");
    t.app.accounts.setRole(t.app.accounts.getByUsername("Oracle").id, "admin");
    await signup(t.base, "Neo");
    await report(t, A, [player(t, "Neo", A, 1, DEV1)]);
    await report(t, B, [player(t, "Neo", B, 1, DEV1)]);
    const r = await call(t, "arp/create", A, { id: id(A), slot: 1, name: "Thomas Anderson" });
    assert.equal(r.status, 200, r.text);
  });
  after(async () => {
    await t.close();
  });

  test("2500 by default, 0 to 100000", () => {
    assert.equal(ARP_DEFAULTS.piecepayCap, 2500);
    assert.deepEqual(ARP_RANGES.piecepayCap, [0, 100000]);
    assert.equal(arpSettings({ piecepayCap: 250000 }).piecepayCap, 100000);
    assert.equal(arpSettings({ piecepayCap: 0 }).piecepayCap, 0);
    assert.equal(arpSettings({ piecepayCap: -5 }).piecepayCap, 2500);
  });

  test("the claim and every renew tell the server the cap", async () => {
    const r = await call(t, "arp/claim", A, { id: id(A), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.piecepayCap, 2500);
    assert.equal((await call(t, "arp/renew", A)).json.piecepayCap, 2500);
  });

  test("a site admin changes it, and every server hears of it", async () => {
    for (const bad of [-1, 100001, 2.5, "3000"]) assert.equal((await set({ piecepayCap: bad })).status, 400, String(bad));
    let r = await set({ piecepayCap: 4000 });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.settings.piecepayCap, 4000);
    assert.equal((await call(t, "arp/renew", A)).json.piecepayCap, 4000);
    assert.equal((await call(t, "arp/renew", B)).json.piecepayCap, 4000);
    assert.equal((await call(t, "arp/claim", A, { id: id(A), slot: 1 })).json.piecepayCap, 4000);
    r = await set({ piecepayCap: 0 });
    assert.equal(r.status, 200, r.text);
    assert.equal((await call(t, "arp/renew", A)).json.piecepayCap, 0);
    // the file without it: the default again
    assert.equal((await set({})).status, 200);
    assert.equal((await call(t, "arp/renew", A)).json.piecepayCap, 2500);
  });

  test("what the character earned this payday goes with it to another server", async () => {
    const ch = (await call(t, "arp/claim", A, { id: id(A), slot: 1 })).json.character;
    let r = await call(t, "arp/release", A, { id: id(A), slot: 1, save: { rev: ch.rev, money: 0, bank: 1200, data: { piecepay: "493833 1200" } } });
    assert.equal(r.status, 200, r.text);
    r = await call(t, "arp/claim", B, { id: id(B), slot: 1 });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.character.data.piecepay, "493833 1200");
    // a server that does not count it leaves the key out, and it stays; null takes it out
    const there = r.json.character;
    r = await call(t, "arp/save", B, { id: id(B), slot: 1, rev: there.rev, money: 0, bank: 1200, data: { hunger: 3 } });
    assert.equal(r.status, 200, r.text);
    let now = (await call(t, "arp/claim", B, { id: id(B), slot: 1 })).json.character;
    assert.equal(now.data.piecepay, "493833 1200");
    r = await call(t, "arp/save", B, { id: id(B), slot: 1, rev: now.rev, money: 0, bank: 1200, data: { piecepay: null } });
    assert.equal(r.status, 200, r.text);
    now = (await call(t, "arp/claim", B, { id: id(B), slot: 1 })).json.character;
    assert.equal(now.data.piecepay, undefined);
  });
});
