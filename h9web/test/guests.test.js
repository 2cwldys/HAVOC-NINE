// How many look at the site without being signed in (lib/guests.js).

import { test } from "node:test";
import assert from "node:assert/strict";
import { startApp, request, signup } from "./helpers.js";
import { createGuests } from "../lib/guests.js";

const page = (agent) => ({ "user-agent": agent, "sec-fetch-site": "same-origin" });

test("guests: each browser once, for five minutes; programs and signed-in people never", () => {
  let t = 1e12;
  const g = createGuests({ now: () => t });
  const saw = (ip, agent, signedIn = false, more = {}) => g.saw({ headers: { ...page(agent), ...more } }, ip, signedIn);
  saw("203.0.113.5", "Firefox");
  saw("203.0.113.5", "Firefox");
  assert.equal(g.count(), 1);
  saw("203.0.113.6", "Firefox");
  saw("203.0.113.7", "Googlebot/2.1");
  saw("203.0.113.8", "Firefox", false, { "sec-fetch-site": undefined });
  assert.equal(g.count(), 2);
  saw("203.0.113.6", "Firefox", true);
  assert.equal(g.count(), 1, "signed in: no guest any more");
  t += 4 * 60000;
  saw("203.0.113.9", "Firefox");
  t += 2 * 60000;
  assert.equal(g.count(), 1, "the first has gone");
});

test("guests: the number is in what the online line reads, and nothing else of them", async () => {
  const t = await startApp({ modules: ["presence"] }, { modulesDir: new URL("../modules", import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, "$1") });
  try {
    const cookie = await signup(t.base, "Neo");
    await request(t.base, "GET", "/api/me", { headers: page("Firefox") });
    await request(t.base, "GET", "/api/me", { headers: page("Edge"), cookie });
    const r = await request(t.base, "GET", "/api/presence/now");
    assert.equal(r.json.siteGuests, 1);
    assert.doesNotMatch(r.text, /Firefox|127\.0\.0\.1/);
  } finally {
    await t.close();
  }
});
