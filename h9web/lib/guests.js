// How many people look at the site without being signed in: a number, nothing more.
//
// Every page asks /api/me who is signed in, and a page that stays open asks again every two minutes (havoc9.org/assets/account.js). Each
// signed-out browser that asks is remembered for five minutes, by a hash of its address and its browser's name under a key made at every
// start. That list is in memory only: no cookie, nothing written down, and neither the address nor the hash is ever shown or logged. Two
// people behind one address with the same browser count as one. Search engines and other programs are left out.

import crypto from "node:crypto";
import { ipKey } from "./ratelimit.js";

const SECONDS = 5 * 60;
const MAX = 20000;
const PROGRAM = /bot|crawl|spider|slurp|preview|headless|curl|wget|python|monitor/i;

export function createGuests({ now = () => Date.now() } = {}) {
  const key = crypto.randomBytes(32), seen = new Map(); // hash -> when, the oldest first
  const mark = (ip, agent) => crypto.createHmac("sha256", key).update(ipKey(ip) + "\0" + agent).digest("base64");
  function tidy() {
    const old = now() - SECONDS * 1000;
    for (const [k, at] of seen) {
      if (at > old && seen.size <= MAX) break;
      seen.delete(k);
    }
  }
  return {
    /** A page asked who is signed in. */
    saw(req, ip, signedIn) {
      const agent = String(req.headers["user-agent"] || "").slice(0, 300);
      if (!agent || PROGRAM.test(agent) || req.headers["sec-fetch-site"] !== "same-origin") return;
      const k = mark(ip, agent);
      seen.delete(k);
      if (!signedIn) seen.set(k, now());
      tidy();
    },
    count() {
      tidy();
      return seen.size;
    },
  };
}
