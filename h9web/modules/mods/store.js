// Reading a release from its author's own web host: manifest.json, its signature, and the first bytes of files, to see that they are there
// and are what their names say. The only place where h9web contacts an address that a member gave, so it is narrow: https with a valid
// certificate, port 443, public addresses only (every address the name has is looked at, and the connection goes to one of those), no
// redirects, nothing compressed, a size and a time for everything. Nothing is kept but the manifest and its signature: no file of a mod
// is ever stored here.

import https from "node:https";
import dns from "node:dns";
import net from "node:net";
import crypto from "node:crypto";
import { MAX_MANIFEST, sha256, headProblem } from "./rules.js";

const NOT_PUBLIC = new net.BlockList();
for (const [a, n] of [["0.0.0.0", 8], ["10.0.0.0", 8], ["100.64.0.0", 10], ["127.0.0.0", 8], ["169.254.0.0", 16], ["172.16.0.0", 12], ["192.0.0.0", 24], ["192.0.2.0", 24],
  ["192.88.99.0", 24], ["192.168.0.0", 16], ["198.18.0.0", 15], ["198.51.100.0", 24], ["203.0.113.0", 24], ["224.0.0.0", 4], ["240.0.0.0", 4]]) NOT_PUBLIC.addSubnet(a, n, "ipv4");
for (const [a, n] of [["2001::", 23], ["2001:db8::", 32], ["2002::", 16], ["3fff::", 20]]) NOT_PUBLIC.addSubnet(a, n, "ipv6");
const GLOBAL6 = new net.BlockList();
GLOBAL6.addSubnet("2000::", 3, "ipv6");

/** Whether this is an address of the public internet. */
export function isPublic(address) {
  const family = net.isIP(address);
  if (family === 4) return !NOT_PUBLIC.check(address, "ipv4");
  return family === 6 && GLOBAL6.check(address, "ipv6") && !NOT_PUBLIC.check(address, "ipv6");
}

export class StoreError extends Error {}

const AGENT = "DeltaPatcher/0.3.0 (havoc9.org)"; // a release's .htaccess may answer DeltaPatcher only

/** request and lookup are the tests' way in. */
export function createStore({ request = https.request, lookup = dns.lookup, timeoutMs = 8000, together = 4, sample = 60 } = {}) {
  let busy = 0;

  function publicOnly(host, opts, done) {
    lookup(host, { all: true, verbatim: true }, (err, found) => {
      if (err) return done(err);
      if (!found.length || !found.every((a) => isPublic(a.address))) return done(new StoreError("The host does not have a public address."));
      return opts.all ? done(null, found) : done(null, found[0].address, found[0].family);
    });
  }

  // One GET: { status, total, body }. first: only that many bytes are wanted; max: more than that is an error.
  function get(url, { max = 0, first = 0 }) {
    return new Promise((resolve, reject) => {
      const headers = { "User-Agent": AGENT, Accept: "*/*", "Accept-Encoding": "identity" };
      if (first) headers.Range = "bytes=0-" + (first - 1);
      const req = request(new URL(url), { method: "GET", headers, agent: false, lookup: publicOnly });
      let over = false;
      const end = (fn, value) => {
        if (over) return;
        over = true;
        clearTimeout(timer);
        fn(value);
        req.destroy();
      };
      const timer = setTimeout(() => end(reject, new StoreError("The host does not answer in time.")), timeoutMs);
      req.on("error", (e) => end(reject, e instanceof StoreError ? e : new StoreError("The host cannot be reached (" + (e.code || "error") + ").")));
      req.on("response", (res) => {
        if (res.statusCode >= 300 && res.statusCode < 400) return end(reject, new StoreError("The host sends us on to another address. Give the address the files are really at."));
        if (res.statusCode !== 200 && res.statusCode !== 206) return end(resolve, { status: res.statusCode, total: null, body: null });
        if (String(res.headers["content-encoding"] || "identity").toLowerCase() !== "identity") return end(reject, new StoreError("The host compresses its answers. Turn that off for the release's folder."));
        const range = /\/(\d+)$/.exec(String(res.headers["content-range"] || "")), length = res.headers["content-length"];
        const total = res.statusCode === 206 ? (range ? Number(range[1]) : null) : length === undefined ? null : Number(length);
        const chunks = [];
        let size = 0;
        const give = () => end(resolve, { status: res.statusCode, total, body: Buffer.concat(chunks) });
        res.on("data", (c) => {
          chunks.push(c);
          size += c.length;
          if (first && size >= first) give();
          else if (!first && size > max) end(reject, new StoreError("What the host sends is too large."));
        });
        res.on("end", give);
        res.on("error", () => end(reject, new StoreError("The host broke off.")));
      });
      req.end();
    });
  }

  async function guarded(fn) {
    if (busy >= together) throw new StoreError("Too many releases are being looked at right now. Try again in a minute.");
    busy++;
    try { return await fn(); } finally { busy--; }
  }

  return {
    /** What is at an address, at most max bytes; null when there is nothing. For our own files on GitHub (goldminenew.js). */
    file: (url, max) => guarded(async () => {
      const r = await get(url, { max });
      if (r.status !== 200 && r.status !== 404) throw new StoreError("The host answers " + r.status + ".");
      return r.status === 200 ? r.body : null;
    }),
    /** { manifest, signature }, both as the exact text. */
    read: (store) => guarded(async () => {
      const m = await get(store + "manifest.json", { max: MAX_MANIFEST });
      if (m.status !== 200) throw new StoreError("There is no manifest.json at " + store + " (answer " + m.status + "). Give the address of the folder DeltaPatcher put the release in.");
      let manifest;
      try {
        manifest = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true }).decode(m.body);
      } catch (e) {
        throw new StoreError("The manifest.json there is not valid.");
      }
      const s = await get(store + "sigs/" + sha256(m.body) + ".sig", { max: 4096 });
      if (s.status !== 200) throw new StoreError("The release is not signed. Turn on signing in DeltaPatcher and release it again: the signature is how players' games know that it comes from you.");
      return { manifest, signature: s.body.toString("utf8") };
    }),
    /** Looks at files: [{ path, message }], those that are missing or not what they say. Of many files a random sample. */
    look: (store, files) => guarded(async () => {
      const pick = files.slice();
      for (let i = pick.length - 1; i > 0; i--) {
        const j = Math.floor(Math.random() * (i + 1));
        [pick[i], pick[j]] = [pick[j], pick[i]];
      }
      pick.length = Math.min(pick.length, sample);
      const problems = [], until = Date.now() + timeoutMs * 4;
      await Promise.all(Array.from({ length: 6 }, async () => {
        for (let f = pick.pop(); f; f = pick.pop()) {
          if (Date.now() > until) throw new StoreError("The host is too slow for us to look at the release. Try again.");
          const r = await get(store + "blobs/" + f.sha256, { first: 64 });
          const why = r.status !== 200 && r.status !== 206 ? (f.size === 0 && r.status === 416 ? "It is empty." : "It is not on the host (answer " + r.status + "). Upload the whole release.")
            : r.total !== null && r.total !== f.size ? "It has another size on the host. Upload the release again." : headProblem(f.path, r.body.subarray(0, 64));
          if (why && problems.length < 20) problems.push({ path: f.path, message: why });
        }
      }));
      return problems;
    }),
    /** One whole file, checked against the manifest and its name, given to sink piece by piece (looks: look.js). Nothing is kept.
     *  line: the one connection all files of a release come over (line()), which its caller closes with destroy(). */
    line: () => new https.Agent({ keepAlive: true, maxSockets: 1 }),
    async pull(store, f, sink, line) {
      const broken = (e) => (e instanceof StoreError ? e : new StoreError(f.path + ": the host broke off (" + (e.code || e.message) + ")."));
      const req = request(new URL(store + "blobs/" + f.sha256), { method: "GET", headers: { "User-Agent": AGENT, Accept: "*/*", "Accept-Encoding": "identity" }, agent: line, lookup: publicOnly });
      req.setTimeout(Math.max(timeoutMs, 1) * 4, () => req.destroy(new StoreError(f.path + ": the host does not answer in time.")));
      try {
        const res = await new Promise((resolve, reject) => { req.on("error", reject); req.on("response", resolve); req.end(); });
        if (res.statusCode !== 200) throw new StoreError(f.path + ": it is not on the host (answer " + res.statusCode + ").");
        if (String(res.headers["content-encoding"] || "identity").toLowerCase() !== "identity") throw new StoreError("The host compresses its answers. Turn that off for the release's folder.");
        const hash = crypto.createHash("sha256");
        let size = 0, head = Buffer.alloc(0);
        for await (const chunk of res) {
          size += chunk.length;
          if (size > f.size) throw new StoreError(f.path + ": it is not the file the manifest names.");
          if (head.length < 64) head = Buffer.concat([head, chunk]).subarray(0, 64);
          hash.update(chunk);
          await sink(chunk);
        }
        if (size !== f.size || hash.digest("hex") !== f.sha256) throw new StoreError(f.path + ": it is not the file the manifest names.");
        const why = headProblem(f.path, head);
        if (why) throw new StoreError(f.path + ": " + why);
      } catch (e) {
        req.destroy();
        throw broken(e);
      }
    },
    /** One whole file, checked against the manifest. For the reviewer's tool (bin/mods-key.js): h9web itself never fetches one. */
    file: (store, f) => guarded(async () => {
      const r = await get(store + "blobs/" + f.sha256, { max: f.size });
      if (r.status !== 200) throw new StoreError(f.path + ": it is not on the host (answer " + r.status + ").");
      if (r.body.length !== f.size || sha256(r.body) !== f.sha256) throw new StoreError(f.path + ": it is not the file the manifest names.");
      return r.body;
    }),
  };
}
