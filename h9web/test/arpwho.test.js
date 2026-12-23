// Who asks: every call of the central ARP database about a player names the player's slot on that server ("at"), and only the slot that gave the proof speaks for the account.
import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup } from "./helpers.js";
import { app, call, report, player, pidOf, clientIdFor, A, DEV1 } from "./arp-helpers.js";

const WEB_DEVICE = Buffer.from("h9-browser-game.", "latin1").toString("hex"); // engine-h9-webproof.patch

describe("the slot that asks", () => {
  let t;
  const idOn = (name) => clientIdFor(pidOf(t, name), A);
  const acc = (name) => t.app.accounts.getByUsername(name).id;
  before(async () => {
    t = await app();
    for (const n of ["Neo", "Trinity", "Smith"]) await signup(t.base, n);
    t.app.accounts.setRole(acc("Neo"), "admin");
    await report(t, A, [player(t, "Neo", A, 3, DEV1)]);
    assert.equal((await call(t, "arp/create", A, { id: idOn("Neo"), at: 3, slot: 1, name: "Anderson" })).status, 200);
    assert.equal((await call(t, "arp/create", A, { id: idOn("Neo"), at: 3, slot: 2, name: "Spare" })).status, 200);
    assert.equal((await call(t, "arp/claim", A, { id: idOn("Neo"), at: 3, slot: 1 })).status, 200);
  });
  after(async () => { await t.close(); });

  test("another slot that carries the id of a proven player gets nothing", async () => {
    const copy = { ...player(t, "Smith", A, 5), id: idOn("Neo") };
    await report(t, A, [player(t, "Neo", A, 3, DEV1), copy]);
    const as5 = { id: idOn("Neo"), at: 5 }, got = {};
    for (const [route, more] of [["characters", {}], ["admin", {}], ["claim", { slot: 1 }], ["save", { slot: 1, rev: 1, money: 7, bank: 7 }], ["release", { slot: 1 }], ["delete", { slot: 2, name: "Spare" }]])
      got[route] = (await call(t, "arp/" + route, A, { ...as5, ...more })).status;
    assert.deepEqual(got, { characters: 403, admin: 403, claim: 403, save: 403, release: 403, delete: 403 });
    // and the player whose id it is plays on
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Neo"), at: 3 })).json.characters.length, 2);
  });

  test("a browser player who is still loading: a slot that carries their id is not them", async () => {
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A });
    const r = await report(t, A, [player(t, "Neo", A, 3, DEV1), { ...player(t, "Smith", A, 6), id: idOn("Trinity"), web: "" }]);
    assert.equal(r.status, 200);
    assert.equal((await call(t, "arp/create", A, { id: idOn("Trinity"), at: 6, slot: 1, name: "Not hers" })).status, 403);
    // their own game answers the server's question from slot 7: it is them, the other entry nobody
    const own = player(t, "Trinity", A, 7, WEB_DEVICE);
    const r2 = await report(t, A, [player(t, "Neo", A, 3, DEV1), { ...player(t, "Smith", A, 6), id: idOn("Trinity") }, own]);
    assert.deepEqual([r2.json.proven, r2.json.accounts[6], r2.json.accounts[7]], [[3, 7], undefined, acc("Trinity")]);
    assert.equal((await call(t, "arp/create", A, { id: idOn("Trinity"), at: 6, slot: 1, name: "Not hers" })).status, 403);
    assert.equal((await call(t, "arp/create", A, { id: idOn("Trinity"), at: 7, slot: 1, name: "Hers" })).status, 200);
    // no device was bound to the account, and none is a second one
    assert.equal(t.app.db.prepare("SELECT count(*) n FROM presence_devices WHERE account_id = ?").get(acc("Trinity")).n, 0);
  });

  test("a page whose game gives the proof: an entry without one is never them, also one that joined later", async () => {
    t.app.events.emit("relay-game-end", { accountId: acc("Trinity"), server: A });
    t.app.events.emit("relay-game-start", { accountId: acc("Trinity"), server: A, proves: true });
    const r = await report(t, A, [player(t, "Neo", A, 3, DEV1), { ...player(t, "Smith", A, 6), id: idOn("Trinity"), joined: t.sec() + 1 }]);
    assert.deepEqual([r.json.proven, r.json.accounts[6]], [[3], undefined]);
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Trinity") })).status, 403);
    const r2 = await report(t, A, [player(t, "Neo", A, 3, DEV1), player(t, "Trinity", A, 7, WEB_DEVICE)]);
    assert.deepEqual(r2.json.proven, [3, 7]);
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Trinity"), at: 7 })).status, 200);
  });

  test("the browsers' device id without the relay's player proves nothing", async () => {
    t.app.events.emit("relay-game-end", { accountId: acc("Trinity"), server: A });
    const r = await report(t, A, [player(t, "Neo", A, 3, DEV1), player(t, "Trinity", A, 7, WEB_DEVICE), player(t, "Smith", A, 8, WEB_DEVICE)]);
    assert.deepEqual(r.json.proven, [3]);
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Trinity"), at: 7 })).status, 403);
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Smith"), at: 8 })).status, 403);
    assert.equal(t.app.db.prepare("SELECT count(*) n FROM presence_devices WHERE account_id = ?").get(acc("Smith")).n, 0);
  });

  test("a plugin of 1.74, which names no slot, goes on as before", async () => {
    await report(t, A, [player(t, "Neo", A, 3, DEV1)]);
    assert.equal((await call(t, "arp/characters", A, { id: idOn("Neo") })).status, 200);
    for (const at of [0, "3", 256, 1.5]) assert.equal((await call(t, "arp/characters", A, { id: idOn("Neo"), at })).status, 400);
  });
});
