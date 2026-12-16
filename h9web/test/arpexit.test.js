// How a character's last session ended (modules/presence/arp.js, unsafe_exit): a release says whether its player left the clean
// way, a lease that runs out while its server goes on without him counts as unsafe, and the next claim says so once.

import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import { signup } from "./helpers.js";
import { A, B, app, call as signed, report, player, pidOf, clientIdFor } from "./arp-helpers.js";

const HIVE = "h9_tsrp_hive";
const NAMES = ["Neo", "Trinity", "Morpheus", "Niobe", "Tank", "Dozer", "Switch", "Apoc", "Ghost", "Mouse"];
const DEV = Object.fromEntries(NAMES.map((n, i) => [n, String(i + 1).padStart(2, "0").repeat(16)]));

let t;
let seq = 0;
const id = (name, server) => clientIdFor(pidOf(t, name), server);
const call = (route, server, fields = {}) => signed(t, "arp/" + route, server, route === "commit" ? { seq: ++seq, ...fields } : fields);
// who is in game on a server, by its plugin's report
const here = (server, names) => report(t, server, names.map((n, i) => player(t, n, server, i + 1, DEV[n])));
// a map of a server, as ARP_H9Central names it in every call
const stay = (mapAt) => ({ onMap: HIVE, mapAt });

async function claim(name, server, more = {}) {
  const r = await call("claim", server, { id: id(name, server), slot: 1, ...more });
  assert.equal(r.status, 200, r.text);
  return r.json;
}

async function release(name, server, more = {}) {
  const r = await call("release", server, { id: id(name, server), slot: 1, ...more });
  assert.equal(r.status, 200, r.text);
}

describe("an unsafe end of a character's last session, told at the next claim", () => {
  before(async () => {
    t = await app();
    for (const n of NAMES) await signup(t.base, n);
    await here(A, NAMES);
    await here(B, NAMES);
    for (const n of NAMES) {
      const r = await call("create", A, { id: id(n, A), slot: 1, name: n + " One" });
      assert.equal(r.status, 200, r.text);
    }
  });
  after(() => t.close());

  test("a release that says clean false: the next claim says unsafeExit, the one after it does not", async () => {
    await claim("Neo", A);
    await release("Neo", A, { clean: false });
    assert.equal((await claim("Neo", B)).unsafeExit, true);
    assert.equal((await claim("Neo", B)).unsafeExit, undefined, "told once");
    await release("Neo", B, { clean: true });
    assert.equal((await claim("Neo", A)).unsafeExit, undefined);
    // the same through a commit's release
    const ch = (await claim("Morpheus", A)).character;
    const r = await call("commit", A, { saves: [{ id: id("Morpheus", A), slot: 1, rev: ch.rev, money: ch.money, bank: ch.bank, release: true, clean: false }] });
    assert.equal(r.status, 200, r.text);
    assert.equal(r.json.saves[0].error, undefined, r.text);
    assert.equal((await claim("Morpheus", B)).unsafeExit, true);
    assert.equal((await claim("Morpheus", B)).unsafeExit, undefined);
  });

  test("a release that says clean true takes the mark off", async () => {
    await claim("Trinity", A);
    await release("Trinity", A, { clean: false });
    await release("Trinity", A, { clean: true });
    assert.equal((await claim("Trinity", B)).unsafeExit, undefined);
  });

  test("a release without clean (a kick, an older server) leaves the mark as it is", async () => {
    await claim("Niobe", A);
    await release("Niobe", A, { clean: false });
    await release("Niobe", A);
    assert.equal((await claim("Niobe", B)).unsafeExit, true);
    await release("Niobe", B);
    assert.equal((await claim("Niobe", A)).unsafeExit, undefined, "and without one there is none");
  });

  test("a lease that ran out without a release while its server went on: unsafeExit", async () => {
    const at = t.sec();
    await claim("Tank", A, stay(at));
    // Tank is gone from A, which goes on with the same map and never lets him go
    await here(A, NAMES.filter((n) => n !== "Tank"));
    let r = await call("renew", A, stay(at));
    assert.equal(r.status, 200, r.text);
    r = await call("claim", B, { id: id("Tank", B), slot: 1 });
    assert.equal(r.status, 409, "A's lease still runs");
    t.advance(200);
    await here(B, NAMES);
    assert.equal((await claim("Tank", B)).unsafeExit, true);
    assert.equal((await claim("Tank", B)).unsafeExit, undefined);
  });

  test("a map change or a server that stops marks nobody; a player back in game is not marked", async () => {
    const at = t.sec();
    await here(A, NAMES);
    for (const n of ["Dozer", "Switch", "Apoc"]) await claim(n, A, stay(at));
    // a report missed Apoc for a moment, and the next one has him again
    await here(A, NAMES.filter((n) => n !== "Apoc"));
    let r = await call("renew", A, stay(at));
    assert.equal(r.status, 200, r.text);
    await here(A, NAMES);
    r = await call("renew", A, stay(at));
    assert.equal(r.status, 200, r.text);
    // the map changes, and Dozer does not come back: the new map's renew does not count him
    await here(A, NAMES.filter((n) => n !== "Dozer"));
    r = await call("renew", A, stay(t.sec()));
    assert.equal(r.status, 200, r.text);
    // then A stops (shut down or crashed): its leases run out, Switch's and Apoc's too
    t.advance(200);
    await here(B, NAMES);
    for (const n of ["Dozer", "Switch", "Apoc"]) assert.equal((await claim(n, B)).unsafeExit, undefined, n);
  });

  test("the host of a local game who closes it: his next claim says unsafeExit, though no release came", async () => {
    await here(A, NAMES);
    await claim("Ghost", A, { host: true });
    // the game closed and took its release down with it; he starts it again at once, the lease still his server's
    assert.equal((await claim("Ghost", A, { host: true })).unsafeExit, true);
    // and once more, after a clean leave: nothing
    await release("Ghost", A, { clean: true });
    assert.equal((await claim("Ghost", A, { host: true })).unsafeExit, undefined);
    // closed again; this time he comes back after the lease ran out
    t.advance(200);
    await here(A, NAMES);
    assert.equal((await claim("Ghost", A)).unsafeExit, true);
    assert.equal((await claim("Ghost", A)).unsafeExit, undefined, "told once");
  });

  test("the host whose save said that leaving is safe (hold false) is not told; hold true marks him again", async () => {
    await here(A, NAMES);
    const at = await claim("Ghost", A, { host: true });
    const save = async (hold, more = {}) => {
      const ch = (await claim("Ghost", A, { host: true, reload: true })).character;
      const r = await call("commit", A, { saves: [{ id: id("Ghost", A), slot: 1, rev: ch.rev, money: ch.money, bank: ch.bank, hold, ...more }] });
      assert.equal(r.status, 200, r.text);
      assert.equal(r.json.saves[0].error, undefined, r.text);
    };
    assert.equal(at.unsafeExit, undefined);
    await save(false);
    assert.equal((await claim("Ghost", A, { host: true })).unsafeExit, undefined);
    await save(false);
    await save(true);
    assert.equal((await claim("Ghost", A, { host: true })).unsafeExit, true);
    await release("Ghost", A, { clean: true });
  });

  test("the host's map change (a release that says nothing, then the reload) is not an unsafe exit", async () => {
    await here(A, NAMES);
    await claim("Mouse", A, { host: true });
    await release("Mouse", A);
    assert.equal((await claim("Mouse", A, { host: true, reload: true })).unsafeExit, undefined);
    // his release says clean false when the game saw him go: that is told too
    await release("Mouse", A, { clean: false });
    assert.equal((await claim("Mouse", A, { host: true })).unsafeExit, true);
    await release("Mouse", A, { clean: true });
    assert.equal((await claim("Mouse", A)).unsafeExit, undefined);
  });
});
