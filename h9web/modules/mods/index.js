// The mods page: players' own maps, models and sounds, listed on havoc9.org/mods/ and installed by the game (docs/MODS_SITE.txt; how the
// page and the game talk to each other is docs/MODS_BRIDGE.txt).
//
// havoc9.org keeps the listing, the pictures, and each release's manifest.json with its signature. The files stay on their author's own
// web host; no file of a mod is ever stored here. Authors publish with DeltaPatcher. A person looks at a mod's first release, and with it
// at the author's key: the approval is a signed text, made here when an admin approves (keys.js), or on a reviewer's own PC (bin/mods-key.js). From then on
// every release signed with that key goes out by itself once the automatic checks pass (rules.js, store.js). With the
// approval key on a reviewer's PC, nobody who breaks in here can add a mod or change one; with it here, that is not so.
//
// The part "mods" of the site (lib/siteflags.js) is closed until an admin opens it. Closed, only admins get an answer, but for what must go
// on: /api/mods/removed, and an author hiding or taking down their own mod.
//
// Nothing about any mod is told without an account that has said yes to the terms: a sign-in on the site, or a linked game's visit (visits.js).
//
// Without an account     GET  /api/mods/terms                     { version, agreed, account, open }: what the page asks first
//                        POST /api/mods/claim                     a takedown request: { about, work, contact, mod }; also while the page is closed
//                        GET  /api/mods/removed                   the signed list of taken-down mods
//                        GET  /api/mods/goldmine/new, /api/mods/goldmine/pics/:name      models that are new in the archive (goldminenew.js);
//                             /api/mods/goldmine/models.json, goldmine-marks.json, goldmine-hidden.txt      the gallery's own lists
//                        GET  /api/mods/updates?ids=17,23         { "17": 4 }: numbers only
// A linked game          POST /api/mods/ticket                    Authorization: Bearer <link token>; so do the next three
//                        POST /api/mods/package/:id/:n, /api/mods/releases, /api/mods/installed
//                        POST /api/mods/enter                     its window, with the ticket
// Signed in              POST /api/mods/terms { version }
// Signed in, terms       GET  /api/mods/list?q=&type=&shelf=&fits=&sort=&in=&page=
//                        GET  /api/mods/mod/:id, /api/mods/picture/:id/:hash/:size (large, small), /api/mods/mod/:id/files/:n?since= (its files, against an earlier release)
//                        POST /api/mods/mod/:id/report { kind, text }
//                        GET  /api/mods/goldmine?from=            the Model Goldmine in the game (goldmine.js): which models the release `from` has
//                        POST /api/mods/goldmine { from, add: [names] | "all", remove: [names] }    a new release of it: { id, version }
//                        POST /api/mods/look { store }            reads a release and says what would be refused
//                        POST /api/mods/submit                    a new mod
// The author             GET  /api/mods/mine
//                        POST /api/mods/mod/:id/release           an update, a shadow patch or a roll back: whatever is at its address now
//                        PUT  /api/mods/mod/:id/release/:n { notes };  POST /api/mods/mod/:id/release/:n/withdraw   one that waits
// The author, an admin   PUT  /api/mods/mod/:id;  PUT /api/mods/mod/:id/pictures { pictures }      at once
//                        POST /api/mods/mod/:id/hide, /show, /takedown { why, sure }
// Admins                 GET  /api/mods/todo                       how many releases, reports and takedown requests wait
//                        GET  /api/mods/staff/:view               waiting, releases, reports, claims, all
//                        GET  /api/mods/review/:id/:n;  POST /api/mods/review/:id/:n { action: approve | return | block, approval, why }
//                        GET, POST /api/mods/review/:id/:n/check       fetches every file once and checks it;  GET .../files   them as one ZIP
//                        POST /api/mods/reports/:id/close, /api/mods/claims/:id/close { outcome }, /api/mods/claims/:id/delete (spam);  POST /api/mods/bar { username, barred, why }
//
// settings (config.json, moduleSettings.mods): approvalKey, the public half (base64) of an approval key that is kept elsewhere; listKeyFile and listKeyText, the
// list key and its signed LISTKEY text, in <dataDir>/modules/mods/ by default; gameManifest, the H9XASH release's manifest.json, for the
// game's version and "replaces N of the game's files"; goldmineMarks, the site's goldmine-marks.json when it is not where vps/ puts it; goldmineNew, false: do not look for new models on GitHub; approveOwn, whether an admin may approve their own mod (true). Without the keys the
// page works, but nothing can be approved and the list of taken-down mods answers 503.

import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";
import crypto from "node:crypto";
import { fileURLToPath } from "node:url";
import { MIGRATIONS } from "./migrations.js";
import { inspectPicture } from "../forum/images.js";
import { cleanText, cleanLine } from "../forum/markup.js";
import { TYPES, SHELVES, checkManifest, compare, fileList, checkMakerSignature, storeAddress, pageAddress, gameText, isGameText, gameVersion, fits, sha256 } from "./rules.js";
import { publicKey, authorText, removedText, sign, verify } from "./signed.js";
import { openKeys } from "./keys.js";
import { createLooks } from "./look.js";
import { createStore, StoreError } from "./store.js";
import { createVisits } from "./visits.js";
import { createGoldmine, ID as GOLDMINE } from "./goldmine.js";

export const REPORT_KINDS = Object.freeze({ stolen: "It is somebody else's work", harmful: "It does harm", broken: "It does not work", other: "Something else" });
const WINDOWS = { day: 86400, week: 7 * 86400, month: 30 * 86400, year: 365 * 86400 };
const PAGE = 24;
const MAX_PICTURES = 5;
const LARGE = { side: 1280, bytes: 600 * 1024 };
const SMALL = { side: 400, bytes: 250 * 1024 };
const SUBMIT_BYTES = 6 * 1024 * 1024;
const CLAIMS_A_DAY = 20;
const OWN_WORDS = "withdrawn by its author";
const HERE = path.dirname(fileURLToPath(import.meta.url));
const LIMITS = {
  submit: { max: 5, windowSeconds: 86400, blockSeconds: 3600, maxBlockSeconds: 86400 }, // new mods, per account
  release: { max: 12, windowSeconds: 86400, blockSeconds: 3600, maxBlockSeconds: 86400 }, // per mod
  look: { max: 30, windowSeconds: 3600, blockSeconds: 600, maxBlockSeconds: 3600 }, // reading a release from its host, per account
  edit: { max: 120, windowSeconds: 3600, blockSeconds: 300, maxBlockSeconds: 3600 },
  goldmine: { max: 300, windowSeconds: 3600, blockSeconds: 60, maxBlockSeconds: 600 }, // changes of the picked models, per account
  report: { max: 10, windowSeconds: 3600, blockSeconds: 1800, maxBlockSeconds: 86400 },
  claim: { max: 2, windowSeconds: 86400, blockSeconds: 86400, maxBlockSeconds: 7 * 86400 }, // per address; CLAIMS_A_DAY for all together
  read: { max: 900, windowSeconds: 60, blockSeconds: 30, maxBlockSeconds: 600 }, // per address
};

// how a release is read from its author's host: the tests put their own here
export const outside = { store: createStore() };

export function createMods(ctx) {
  const { db, transaction: tx, router: r, auth, accounts, terms, audit, log, settings } = ctx;
  const { HttpError } = ctx.http;
  const now = () => Math.floor(Date.now() / 1000);
  const limits = Object.fromEntries(Object.entries({ ...LIMITS, ...settings.limits }).map(([k, v]) => [k, new ctx.limits.RateLimiter(v)]));
  const visits = createVisits({ accounts, events: ctx.events, now });
  const iso = (t) => (t ? new Date(t * 1000).toISOString() : null);
  const isAdmin = (a) => !!a && auth.roleAtLeast(a, "admin");
  const bad = (message, code = "invalid", body) => new HttpError(400, code, message, body ? { body } : {});
  const nothing = () => new HttpError(404, "not_found", "There is no such mod.");

  const q = {
    item: db.prepare("SELECT * FROM mods_items WHERE id = ?"),
    items: db.prepare("SELECT * FROM mods_items ORDER BY id DESC"),
    mine: db.prepare("SELECT * FROM mods_items WHERE owner_id = ? ORDER BY id DESC"),
    owned: db.prepare("SELECT DISTINCT owner_id AS id FROM mods_items WHERE owner_id IS NOT NULL"),
    sameName: db.prepare("SELECT i.id FROM mods_items i JOIN mods_releases v ON v.mod_id = i.id WHERE v.key = ? AND v.name = ? COLLATE NOCASE AND i.id <> ? AND v.state IN ('waiting', 'out') LIMIT 1"),
    addItem: db.prepare(`INSERT INTO mods_items (owner_id, title, summary, description, credits, type, shelf, page, store, made_for, works_to, created_at, updated_at)
      VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`),
    setFor: db.prepare("UPDATE mods_items SET made_for = ?, works_to = ? WHERE id = ?"),
    setItem: db.prepare("UPDATE mods_items SET title = ?, summary = ?, description = ?, credits = ?, type = ?, shelf = ?, page = ?, store = ?, made_for = ?, works_to = ?, updated_at = ? WHERE id = ?"),
    touch: db.prepare("UPDATE mods_items SET updated_at = ?, listed_at = coalesce(listed_at, ?) WHERE id = ?"),
    setAuthor: db.prepare("UPDATE mods_items SET author_key = ?, author_name = ?, author_serial = ?, author_text = ? WHERE id = ?"),
    setState: db.prepare("UPDATE mods_items SET state = ?, state_by = ?, state_why = ?, state_at = ? WHERE id = ?"),
    orphan: db.prepare("UPDATE mods_items SET owner_id = NULL WHERE id = ?"),
    gone: db.prepare("SELECT id AS mod, state_at AS at, state_why AS why FROM mods_items WHERE state = 'gone' ORDER BY id"),
    release: db.prepare("SELECT * FROM mods_releases WHERE mod_id = ? AND n = ?"),
    releases: db.prepare("SELECT id, mod_id, n, label, name, published, notes, manifest_sha256, key, files, bytes, replaces, state, reason, decided_by, decided_at, created_at FROM mods_releases WHERE mod_id = ? ORDER BY n DESC"),
    current: db.prepare("SELECT * FROM mods_releases WHERE mod_id = ? AND state = 'out' ORDER BY n DESC LIMIT 1"),
    before: db.prepare("SELECT * FROM mods_releases WHERE mod_id = ? AND n < ? AND state = 'out' ORDER BY n DESC LIMIT 1"),
    waiting: db.prepare("SELECT mod_id, n FROM mods_releases WHERE state = 'waiting' ORDER BY id"),
    latest: db.prepare("SELECT mod_id, n FROM mods_releases WHERE state IN ('out', 'blocked') ORDER BY id DESC LIMIT 100"),
    addRelease: db.prepare(`INSERT INTO mods_releases (mod_id, n, label, name, published, notes, manifest, manifest_sha256, signature, key, files, bytes, replaces, state, decided_at, created_at)
      VALUES (?, (SELECT coalesce(max(n), 0) + 1 FROM mods_releases WHERE mod_id = ?), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING n`),
    setNotes: db.prepare("UPDATE mods_releases SET notes = ? WHERE id = ?"),
    decide: db.prepare("UPDATE mods_releases SET state = ?, reason = ?, decided_by = ?, decided_at = ? WHERE id = ?"),
    pictures: db.prepare("SELECT hash, width, height FROM mods_pictures WHERE mod_id = ? ORDER BY pos"),
    picture: db.prepare("SELECT * FROM mods_pictures WHERE mod_id = ? AND hash = ? LIMIT 1"),
    preview: db.prepare("SELECT small FROM mods_pictures WHERE mod_id = ? ORDER BY pos LIMIT 1"),
    dropPictures: db.prepare("DELETE FROM mods_pictures WHERE mod_id = ?"),
    addPicture: db.prepare("INSERT INTO mods_pictures (mod_id, pos, hash, type, width, height, data, small) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"),
    install: db.prepare("INSERT OR IGNORE INTO mods_installs (who, mod_id, n, at) VALUES (?, ?, ?, ?)"),
    installs: db.prepare("SELECT mod_id, count(*) AS n FROM mods_installs WHERE at >= ? GROUP BY mod_id"),
    addEvent: db.prepare("INSERT INTO mods_events (mod_id, n, at, account_id, who, action, why) VALUES (?, ?, ?, ?, ?, ?, ?)"),
    events: db.prepare("SELECT * FROM mods_events WHERE mod_id = ? ORDER BY id DESC LIMIT 100"),
    addReport: db.prepare("INSERT INTO mods_reports (mod_id, n, account_id, kind, text, created_at) VALUES (?, ?, ?, ?, ?, ?)"),
    openReport: db.prepare("SELECT 1 FROM mods_reports WHERE mod_id = ? AND account_id = ? AND closed_at IS NULL"),
    reports: db.prepare("SELECT * FROM mods_reports ORDER BY closed_at IS NOT NULL, id DESC LIMIT 200"),
    closeReport: db.prepare("UPDATE mods_reports SET closed_at = ?, closed_by = ?, outcome = ? WHERE id = ? AND closed_at IS NULL"),
    addClaim: db.prepare("INSERT INTO mods_claims (mod_id, about, work, contact, created_at) VALUES (?, ?, ?, ?, ?)"),
    claimsSince: db.prepare("SELECT COUNT(*) AS n FROM mods_claims WHERE created_at > ?"),
    sameClaim: db.prepare("SELECT 1 FROM mods_claims WHERE closed_at IS NULL AND work = ? AND contact = ?"),
    dropClaim: db.prepare("DELETE FROM mods_claims WHERE id = ?"),
    claims: db.prepare("SELECT * FROM mods_claims ORDER BY closed_at IS NOT NULL, id DESC LIMIT 200"),
    closeClaim: db.prepare("UPDATE mods_claims SET closed_at = ?, closed_by = ?, outcome = ? WHERE id = ? AND closed_at IS NULL"),
    barred: db.prepare("SELECT * FROM mods_barred WHERE account_id = ?"),
    bar: db.prepare("INSERT OR REPLACE INTO mods_barred (account_id, at, by_id, why) VALUES (?, ?, ?, ?)"),
    unbar: db.prepare("DELETE FROM mods_barred WHERE account_id = ?"),
    removed: db.prepare("SELECT * FROM mods_removed WHERE id = 1"),
    setRemoved: db.prepare("INSERT OR REPLACE INTO mods_removed (id, serial, issued, key_id, body, signed) VALUES (1, ?, ?, ?, ?, ?)"),
  };

  // ---- the keys, and the signed list of taken-down mods ----------------------------------------------------------------------------

  const keys = openKeys({ settings, dataDir: ctx.dataDir, log });
  const goldmine = createGoldmine({ db, dataDir: ctx.dataDir, keys, settings, log, now, get: (url, max) => outside.store.ours(url, max) });
  const looks = createLooks({ store: () => outside.store });

  // The list is signed again when what it says has changed, or the key; its number only goes up.
  function writeRemoved() {
    const list = keys.list;
    if (!list) return;
    const gone = q.gone.all().map((g) => ({ ...g, why: gameText(g.why || "", 120) || "taken down" }));
    const body = JSON.stringify(gone), was = q.removed.get();
    if (was && was.body === body && was.key_id === list.id) return;
    const serial = (was ? was.serial : 0) + 1, issued = now();
    q.setRemoved.run(serial, issued, list.id, body, sign(removedText({ serial, issued, gone }), list.key));
    log.info("mods.removed_list", { serial, mods: gone.length });
  }

  // ---- what the game itself holds ------------------------------------------------------------------------------------------------------

  const names = new Set(fs.readFileSync(path.join(HERE, "gamenames.txt"), "utf8").split(/\r?\n/).filter((l) => l && !l.startsWith("#")));
  let official = { stamp: null, paths: new Set(), build: null };
  function game() {
    if (!settings.gameManifest) return official;
    let fd = null;
    try {
      fd = fs.openSync(settings.gameManifest, "r"); // one open file for the look and the read, so both are of the same list
      const st = fs.fstatSync(fd), stamp = st.mtimeMs + ":" + st.size;
      if (stamp !== official.stamp) {
        const m = JSON.parse(fs.readFileSync(fd, "utf8")), paths = new Set();
        for (const f of m.files) {
          const p = /^(?:ts|valve)\/(.+)$/.exec(String(f.path).replace(/\\/g, "/").toLowerCase());
          if (p) paths.add(p[1]);
        }
        official = { stamp, paths, build: gameVersion(String(m.build || "")) };
      }
    } catch (e) {
      log.warn("mods.game_manifest", { error: e.message });
    } finally {
      if (fd !== null) fs.closeSync(fd);
    }
    return official;
  }

  // the version with the letter of the patch the site hands out ("1.75b"): release.json lies beside the page the game is downloaded from
  function gameNow() {
    const build = game().build;
    try {
      const r = JSON.parse(fs.readFileSync(settings.releaseFile || path.join(HERE, "..", "..", "..", "site", "downloads", "release.json"), "utf8"));
      if (build && r.build === build && typeof r.patch === "string" && /^[a-z]$/.test(r.patch)) return build + r.patch;
    } catch (e) { /* no patch with a letter */ }
    return build;
  }

  // ---- who is asking ---------------------------------------------------------------------------------------------------------------------

  const open = () => ctx.site.isOpen("mods");
  // while the page is closed its admins look around in it, on the site and in the game linked to their account
  const mayLook = (a) => open() || isAdmin(a);
  function limit(kind, key) {
    const l = limits[kind].hit(key);
    if (!l.ok) throw new HttpError(429, "rate_limited", "Too many tries. Wait " + Math.max(1, Math.ceil(l.retryAfter / 60)) + " minutes and try again.", { headers: { "Retry-After": String(l.retryAfter) } });
  }
  const closed = () => new HttpError(503, "mods_closed", "The mods page is not open yet.");
  // rc.account: the site's own sign-in, or the linked game that opened this window; rc.visit: it is the latter, which is never staff
  const anyone = (fn) => auth.optionalSession(async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    if (!rc.account) {
      rc.account = visits.of(req);
      rc.visit = !!rc.account;
    }
    rc.staff = !rc.visit && isAdmin(rc.account);
    return fn(rc);
  });
  const signedIn = (fn, { always = false } = {}) => anyone((rc) => {
    if (!always && !mayLook(rc.account)) throw closed();
    if (!rc.account) throw new HttpError(401, "not_signed_in", "Sign in first: the mods are for people with a havoc9.org account.");
    return fn(rc);
  });
  const agreed = (a) => !!a && terms.agreed(a.id);
  const needTerms = () => new HttpError(403, "terms", "Read the terms and say yes to them first.");
  const member = (fn) => signedIn((rc) => {
    if (!agreed(rc.account)) throw needTerms();
    return fn(rc);
  });
  const admin = (fn) => auth.requireRole("admin", async (req, res, rc) => fn(rc));
  // a linked game, by its link token. Its answers are JSON with an error status, as the page's.
  const linked = (fn) => async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    const m = /^Bearer ([A-Za-z0-9_-]{43})$/.exec(String(req.headers.authorization || ""));
    const a = m && accounts.byLinkToken ? accounts.byLinkToken(m[1]) : null;
    if (!mayLook(a)) throw closed();
    if (!a) throw new HttpError(401, "not_linked", "This game is not linked to a havoc9.org account.");
    if (accounts.isBanned(a, now())) throw new HttpError(403, "account_suspended", "This account is suspended.");
    rc.account = a;
    return fn(rc);
  };
  const number = (s) => (/^[1-9]\d{0,9}$/.test(String(s)) && Number(s) <= 2147483647 ? Number(s) : 0);

  const visible = (item) => !!item && item.state === "shown" && item.owner_id !== null && !!q.current.get(item.id);
  function itemOf(rc, { change = false, authorOnly = false } = {}) {
    const item = q.item.get(number(rc.params.id));
    const mine = !!item && item.owner_id === rc.account.id;
    if (!item || (!mine && !rc.staff && !visible(item))) throw nothing();
    if (change && !mine && (authorOnly || !rc.staff)) throw new HttpError(403, "forbidden", "Only its author can do that.");
    return { item, mine };
  }
  function mayPublish(a) {
    const b = q.barred.get(a.id);
    if (b) throw new HttpError(403, "barred", "This account may not send in mods any more. Reason: " + b.why);
  }

  function event(item, n, account, who, action, why = null) {
    q.addEvent.run(item.id, n, now(), account ? account.id : null, who, action, why);
    if (who === "staff") audit.record({ actor: account, action: "mods." + action, target: item.owner_id ? accounts.getById(item.owner_id) : null, subject: "mod " + item.id + (n ? " release " + n : ""), detail: item.title + (why ? ": " + why : "") });
  }
  const nameOf = (id) => (id ? accounts.getById(id)?.username || null : null);

  // ---- what is sent in ---------------------------------------------------------------------------------------------------------------------

  function text(v, what, { min = 0, max, line = false }) {
    if (v !== undefined && v !== null && typeof v !== "string") throw bad(what + " must be text.");
    const t = line ? cleanLine(v || "") : cleanText(v || "");
    if (t.length < min) throw bad(t ? what + ": write at least " + min + " characters." : what + " is missing.");
    if (t.length > max) throw bad(what + ": at most " + max + " characters; it has " + t.length + ".");
    return t;
  }
  function address(raw) {
    const s = storeAddress(raw);
    if (s.error) throw bad(s.error);
    return s.url;
  }
  // which version of the game a mod is made for, or null
  const forGame = (v, what) => {
    if (v === undefined || v === null || v === "") return null;
    const g = gameVersion(v);
    if (!g) throw bad(what + ": write a version of H9XASH, such as 1.75 or 1.75b.");
    return g;
  };

  function details(b) {
    const title = text(b.title, "The name", { min: 3, max: 60, line: true });
    if (gameText(title, 60).length < 3) throw bad("The name needs some plain letters or digits, for the game to show.");
    if (!Object.hasOwn(TYPES, b.type)) throw bad("Choose what kind of mod it is.");
    if (!Object.hasOwn(SHELVES, b.shelf)) throw bad("Choose whether it is finished or in progress.");
    const page = pageAddress(b.page);
    if (page.error) throw bad(page.error);
    return {
      title, type: b.type, shelf: b.shelf, store: address(b.store), page: page.url,
      summary: text(b.summary, "The short description", { min: 10, max: 200, line: true }),
      description: text(b.description, "The description", { max: 6000 }),
      credits: text(b.credits, "Who made what", { min: 3, max: 3000 }),
      made_for: forGame(b.madeFor, "Made for"), works_to: forGame(b.worksTo, "Works up to"),
    };
  }

  const manifestOf = (v) => zlib.inflateSync(v.manifest).toString("utf8");
  const filesOf = (v) => JSON.parse(manifestOf(v)).files.map(({ path: p, sha256: h, size }) => ({ path: p, sha256: h, size }));

  // Reads what is at the address now and checks all of it: the texts, the signature, the files' names, and that the files are there and
  // are what they say (those that the release before did not have). item: the mod it is a release of, null for a new one.
  async function release(store, item) {
    let text;
    try {
      text = await outside.store.read(store);
    } catch (e) {
      if (e instanceof StoreError) throw bad(e.message, "host");
      throw e;
    }
    const m = checkManifest(text.manifest, { names, official: game().paths });
    const s = checkMakerSignature(text.signature, text.manifest);
    const problems = m.problems.slice();
    if (s.error) problems.unshift({ path: null, message: s.error });
    else if (m.name && q.sameName.get(s.key.text, m.name, item ? item.id : 0)) problems.unshift({ path: null, message: "You have another mod here whose release carries the name " + m.name + ". Give each mod its own name in DeltaPatcher." });
    if (m.published > now() + 3600) problems.unshift({ path: null, message: "The release is dated in the future. Set your computer's clock and release it again." });
    const before = item ? q.current.get(item.id) : null;
    if (item) {
      const last = Math.max(0, ...q.releases.all(item.id).filter((x) => x.state === "out" || x.state === "waiting" || x.state === "blocked").map((x) => x.published));
      if (m.published <= last) problems.unshift({ path: null, message: "This release is not newer than your last one here. Publish it again in DeltaPatcher, also when you go back to older files: that gives it today's date." });
    }
    if (!problems.length) {
      const had = new Set(before ? filesOf(before).map((f) => f.sha256) : []);
      try {
        problems.push(...await outside.store.look(store, m.list.filter((f) => !had.has(f.sha256))));
      } catch (e) {
        if (e instanceof StoreError) throw bad(e.message, "host");
        throw e;
      }
    }
    return { ...m, ...text, problems, key: s.key || null };
  }
  const refuse = (m) => { if (m.problems.length) throw bad("This release cannot go in the list yet.", "refused_files", { problems: m.problems, more: m.more }); };
  function putRelease(modId, m, notes, state) {
    const bytes = Buffer.from(m.manifest, "utf8"), t = now();
    return q.addRelease.get(modId, modId, m.version, m.name, m.published, notes, zlib.deflateSync(bytes), sha256(bytes), m.signature, m.key.text, m.files, m.bytes, m.replaces, state, state === "out" ? t : null, t).n;
  }

  // The pictures come from the page already drawn again in both sizes. What else a file held goes here (forum/images.js): the size is
  // read from the picture itself, and only a JPG's or PNG's own parts are kept.
  function pictures(given, have = []) {
    if (!Array.isArray(given) || !given.length) throw bad("Add at least one picture of your mod.");
    if (given.length > MAX_PICTURES) throw bad("At most " + MAX_PICTURES + " pictures.");
    const one = (b64, { side, bytes }, types) => {
      const buf = typeof b64 === "string" && b64.length <= bytes * 1.4 && /^[A-Za-z0-9+/]+=*$/.test(b64) ? Buffer.from(b64, "base64") : null;
      if (!buf || buf.length > bytes) throw bad("A picture is missing or too large.");
      const p = inspectPicture(buf, { maxSide: side, maxFrames: 1 });
      if (!p.ok) throw bad(p.message);
      if (!types.includes(p.type)) throw bad("Pictures must be JPG or PNG.");
      return p;
    };
    const out = given.map((g) => {
      if (g && typeof g === "object" && typeof g.hash === "string") {
        const p = have.find((x) => x.hash === g.hash);
        if (!p) throw bad("One of the pictures is not there any more. Choose it again.");
        return p;
      }
      const large = one(g?.large, LARGE, ["image/png", "image/jpeg"]), small = one(g?.small, SMALL, ["image/png"]);
      return { hash: sha256(Buffer.concat([large.data, small.data])).slice(0, 32), type: large.type, width: large.width, height: large.height, data: large.data, small: small.data };
    });
    if (new Set(out.map((p) => p.hash)).size !== out.length) throw bad("The same picture is there twice.");
    return out;
  }
  function putPictures(modId, list) {
    q.dropPictures.run(modId);
    list.forEach((p, i) => q.addPicture.run(modId, i, p.hash, p.type, p.width, p.height, p.data, p.small));
  }

  // ---- what is shown -------------------------------------------------------------------------------------------------------------------------

  const counts = (since) => new Map(q.installs.all(since).map((x) => [x.mod_id, x.n]));
  const releaseView = (v) => ({ version: v.n, label: v.label, notes: v.notes, files: v.files, bytes: v.bytes, replaces: v.replaces, state: v.state, reason: v.reason, created: iso(v.created_at), decided: iso(v.decided_at), published: iso(v.published) });
  const pictureViews = (item) => q.pictures.all(item.id).map((p) => ({ hash: p.hash, width: p.width, height: p.height, large: "/api/mods/picture/" + item.id + "/" + p.hash + "/large", small: "/api/mods/picture/" + item.id + "/" + p.hash + "/small" }));
  function card(item, v, total) {
    return {
      id: item.id, title: item.title, summary: item.summary, by: nameOf(item.owner_id), type: item.type, shelf: item.shelf, state: item.state,
      madeFor: item.made_for, worksTo: item.works_to, listed: iso(item.listed_at), updated: iso(v?.decided_at || item.updated_at), installs: total.get(item.id) || 0,
      picture: pictureViews(item)[0]?.small || null, release: v ? { version: v.n, label: v.label, bytes: v.bytes, files: v.files, replaces: v.replaces } : null,
    };
  }
  function full(item, { inside }, total = counts(0)) {
    return {
      ...card(item, q.current.get(item.id), total), description: item.description, credits: item.credits, page: item.page, host: new URL(item.store).hostname, pictures: pictureViews(item),
      releases: q.releases.all(item.id).filter((v) => inside || v.state === "out").map(releaseView),
      ...(inside ? { store: item.store, stateBy: item.state_by, stateWhy: item.state_why, stateAt: iso(item.state_at) } : {}),
    };
  }

  // ---- without an account ----------------------------------------------------------------------------------------------------------------------

  r.get("/api/mods/terms", anyone((rc) => rc.json(200, {
    version: terms.version, agreed: agreed(rc.account), open: open(), account: rc.account ? { username: rc.account.username, admin: rc.staff, game: !!rc.visit, early: isAdmin(rc.account) } : null,
  })));

  // for an admin's menu: how much waits in the Admin tab
  r.get("/api/mods/todo", admin((rc) => {
    const n = (list) => list.filter((x) => !x.closed_at).length;
    rc.json(200, { waiting: q.waiting.all().length, reports: n(q.reports.all()), claims: n(q.claims.all()) });
  }));

  // also while the page is closed: whoever's work it is must always reach us
  r.post("/api/mods/claim", anyone(async (rc) => {
    const b = await rc.body({ maxBytes: 32 * 1024 });
    const about = text(b.about, "Which mod it is", { min: 1, max: 200, line: true });
    const work = text(b.work, "Your work, and what the mod uses of it", { min: 20, max: 4000 });
    const contact = text(b.contact, "How we reach you", { min: 5, max: 200, line: true });
    const item = q.item.get(number(b.mod));
    // against spam: a field no person sees, the same request again, so many a day from one address, and so many a day from everybody
    if (b.empty) throw bad("This form was filled in by a program.");
    if (q.sameClaim.get(work, contact)) throw new HttpError(409, "have_it", "We have this request already. An admin will read it.");
    const elsewhere = " If it cannot wait, write to an admin in the HAVOC 9 Discord.";
    if (!limits.claim.hit(ctx.limits.ipKey(rc.ip)).ok) throw new HttpError(429, "rate_limited", "You have sent as many requests as one day allows." + elsewhere);
    if (q.claimsSince.get(now() - 86400).n >= CLAIMS_A_DAY) throw new HttpError(429, "rate_limited", "Too many requests came in today. Try again tomorrow." + elsewhere);
    q.addClaim.run(item ? item.id : null, about, work, contact, now());
    log.info("mods.claim", { mod: item ? item.id : null });
    rc.json(201, { ok: true });
  }));

  r.get("/api/mods/removed", async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    if (!keys.list) throw new HttpError(503, "not_ready", "There is no list of taken-down mods yet.");
    writeRemoved();
    rc.send(200, keys.list.signed.trimEnd() + "\n\n" + q.removed.get().signed, "text/plain; charset=utf-8", { "Cache-Control": "public, max-age=60" });
  });

  r.get("/api/mods/updates", anyone((rc) => {
    if (!mayLook(rc.account)) throw closed();
    const ids = (rc.query.get("ids") || "").split(",").filter(Boolean);
    if (ids.length > 100 || !ids.every(number)) throw bad("ids: at most 100 numbers.");
    const out = {};
    for (const id of new Set(ids.map(number))) if (visible(q.item.get(id))) out[id] = q.current.get(id).n;
    rc.json(200, out);
  }));

  // The goldmine's new models and their pictures. Open to everybody, like the page itself, which is no part of the mods pages.
  r.get("/api/mods/goldmine/new", async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    rc.send(200, JSON.stringify(goldmine.news()), "application/json; charset=utf-8", { "Cache-Control": "public, max-age=300" });
  });
  // The gallery's own lists once more: Cloudflare's human check stands before /goldmine/, and the game's window cannot pass it
  // (docs/DEPLOY_CLOUDFLARE.txt, section 9)
  for (const [name, age] of [["models.json", 3600], ["goldmine-marks.json", 0], ["goldmine-hidden.txt", 0]]) r.get("/api/mods/goldmine/" + name, async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    const file = goldmine.siteFile(name);
    if (!file) throw new HttpError(404, "not_found", "There is no such list.");
    rc.send(200, file, (name.endsWith(".txt") ? "text/plain" : "application/json") + "; charset=utf-8", { "Cache-Control": age ? "public, max-age=" + age : "no-cache" });
  });
  r.get("/api/mods/goldmine/pics/:name", async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    const pic = goldmine.fresh.picture(String(rc.params.name));
    if (!pic) throw new HttpError(404, "not_found", "There is no such picture.");
    rc.send(200, pic, "image/webp", { "Cache-Control": "public, max-age=604800, immutable" });
  });

  // ---- a linked game ---------------------------------------------------------------------------------------------------------------------------------

  const game_ = { csrf: false }; // the game is not one of the site's pages; its link token says who it is
  r.post("/api/mods/ticket", linked((rc) => rc.json(200, visits.ticket(rc.account.id))), game_);

  // its window's first request. The header is one that no form or link on another page can send, so nobody signs a visitor in as somebody else.
  r.post("/api/mods/enter", async (req, res, rc) => {
    limit("read", ctx.limits.ipKey(rc.ip));
    let form = "";
    for await (const c of req) {
      form += c.toString("latin1");
      if (form.length > 1024) throw new HttpError(413, "payload_too_large", "The request is too large.");
    }
    const cookie = req.headers["x-h9-game"] === "1" ? visits.enter(new URLSearchParams(form).get("ticket")) : null;
    rc.send(303, "", "text/plain; charset=utf-8", { Location: "/mods/", "Cache-Control": "no-store", ...(cookie ? { "Set-Cookie": cookie } : {}) });
  }, game_);

  const withTerms = (fn) => linked((rc) => {
    if (!agreed(rc.account)) throw needTerms();
    return fn(rc);
  });
  r.post("/api/mods/package/:id/:n", withTerms((rc) => {
    if (number(rc.params.id) === GOLDMINE) {
      const p = goldmine.ready ? goldmine.package(rc.account, number(rc.params.n)) : null, build = game().build;
      if (!p) throw nothing();
      return rc.json(200, { ...p, madeFor: build, worksTo: build });
    }
    const item = q.item.get(number(rc.params.id)), v = item ? q.release.get(item.id, number(rc.params.n)) : null;
    if (!visible(item) || !v || v.state !== "out" || v.key !== item.author_key || v.name !== item.author_name) throw nothing();
    const small = q.preview.get(item.id)?.small;
    rc.json(200, { store: item.store, author: item.author_text, manifest: manifestOf(v), signature: v.signature, title: gameText(item.title, 60), by: gameText(nameOf(item.owner_id) || "", 40), madeFor: item.made_for, worksTo: item.works_to, preview: small ? Buffer.from(small).toString("base64") : null });
  }), game_);

  r.post("/api/mods/releases", withTerms(async (rc) => {
    const id = number((await rc.body()).id), item = q.item.get(id);
    if (id === GOLDMINE) return rc.json(200, { releases: goldmine.releases(rc.account) });
    if (!visible(item)) throw nothing();
    rc.json(200, { releases: q.releases.all(item.id).filter((v) => v.state === "out" && v.key === item.author_key && v.name === item.author_name).slice(0, 10).map((v) => ({ version: v.n, label: v.label, date: iso(v.published) })) });
  }), game_);

  // What is counted: a mod that is in place, once for each account, mod and release. Not an update, and not the author's own.
  r.post("/api/mods/installed", withTerms(async (rc) => {
    const b = await rc.body();
    if (number(b.id) === GOLDMINE) return rc.json(200, { ok: true }); // who picked what is not counted
    const item = q.item.get(number(b.id)), v = item ? q.release.get(item.id, number(b.version)) : null;
    if (!visible(item) || !v || v.state !== "out") throw nothing();
    if (b.update !== true && item.owner_id !== rc.account.id) q.install.run(ctx.dataKey.index(rc.account.id + ":" + item.id + ":" + v.n, "mods-installs"), item.id, v.n, now());
    rc.json(200, { ok: true });
  }), game_);

  // ---- members ---------------------------------------------------------------------------------------------------------------------------------------------

  r.post("/api/mods/terms", signedIn(async (rc) => {
    if ((await rc.body()).version !== terms.version) throw bad("The terms have changed. Load the page again and read them.", "old_terms");
    terms.agree(rc.account.id, now());
    rc.json(200, { ok: true });
  }));

  const goldmineReady = () => { if (!goldmine.ready) throw new HttpError(503, "not_ready", "Models cannot be installed from here at the moment."); };
  r.get("/api/mods/goldmine", member((rc) => {
    goldmineReady();
    rc.json(200, goldmine.state(rc.account, number(rc.query.get("from"))));
  }));
  r.post("/api/mods/goldmine", member(async (rc) => {
    goldmineReady();
    const b = await rc.body({ maxBytes: 128 * 1024 }), names = (l) => Array.isArray(l) && l.length <= 5000 && l.every((n) => typeof n === "string");
    const from = b.from ? number(b.from) : 0, add = b.add ?? [], remove = b.remove ?? [];
    if ((b.from && !from) || from > now() + 86400 || !(add === "all" || names(add)) || !names(remove)) throw bad("Choose the models again.");
    limit("goldmine", rc.account.id);
    const p = goldmine.pick(rc.account, { from, add, remove });
    if (p.unknown !== undefined) throw bad("One of these models is not offered any more. Load the page again.");
    if (p.same) throw bad("The game has these models already.", "same");
    if (p.empty) throw bad("No model would be left.", "empty");
    rc.json(200, { id: GOLDMINE, version: p.version });
  }));

  // the gallery's buttons for admins (havoc9.org/goldmine/goldmine.js): NSFW and hidden, on the running site at once
  r.post("/api/mods/goldmine/mark", admin(async (rc) => {
    const b = await rc.body({ maxBytes: 4096 }), flag = (v) => typeof v === "boolean";
    if (typeof b.name !== "string" || flag(b.hidden) === flag(b.nsfw)) throw bad("Say which model, and hidden or nsfw.");
    if (!goldmine.marked) throw new HttpError(503, "not_ready", "This server has no goldmine folder.");
    let now;
    try { now = goldmine.mark(b); } catch (e) {
      log.warn("mods.goldmine_mark", { error: e.message });
      if (e.code === "EACCES" || e.code === "EPERM") throw new HttpError(503, "not_ready", "The server may not write its list of marks yet. The next deploy of the site gives it the permission.");
      throw e.code ? e : new HttpError(409, "refused", e.message);
    }
    if (!now) throw new HttpError(404, "not_found", "There is no such model. Load the page again.");
    audit.record({ actor: rc.account, action: "mods.goldmine." + (flag(b.hidden) ? (b.hidden ? "hide" : "unhide") : b.nsfw ? "nsfw" : "sfw"), subject: "model " + b.name });
    rc.json(200, { models: now });
  }));

  r.get("/api/mods/list", member((rc) => {
    const words = cleanLine(rc.query.get("q") || "").slice(0, 60).toLowerCase().split(" ").filter(Boolean);
    const type = rc.query.get("type") || "", shelf = rc.query.get("shelf") || "", sort = rc.query.get("sort") || "new";
    const fit = gameVersion(rc.query.get("fits") || ""), span = Object.hasOwn(WINDOWS, rc.query.get("in") || "") ? rc.query.get("in") : "all";
    const total = counts(0), lately = span === "all" ? null : counts(now() - WINDOWS[span]);
    const found = [];
    for (const item of q.items.all()) {
      if (item.state !== "shown" || item.owner_id === null || (type && item.type !== type) || (shelf && item.shelf !== shelf) || (fit && !fits(fit, item.made_for, item.works_to))) continue;
      const v = q.current.get(item.id);
      if (!v) continue;
      const hay = (item.title + " " + (nameOf(item.owner_id) || "") + " " + item.summary + " " + item.description).toLowerCase();
      if (words.every((w) => hay.includes(w))) found.push([item, v]);
    }
    const popular = lately || total;
    if (sort === "name") found.sort((a, b) => a[0].title.localeCompare(b[0].title));
    else if (sort === "updated") found.sort((a, b) => b[1].decided_at - a[1].decided_at || b[1].id - a[1].id);
    else if (sort === "popular") found.sort((a, b) => (popular.get(b[0].id) || 0) - (popular.get(a[0].id) || 0) || b[0].listed_at - a[0].listed_at || b[0].id - a[0].id);
    else found.sort((a, b) => b[0].listed_at - a[0].listed_at || b[0].id - a[0].id);
    const pages = Math.max(1, Math.ceil(found.length / PAGE)), page = Math.min(pages, number(rc.query.get("page")) || 1);
    rc.json(200, {
      mods: found.slice((page - 1) * PAGE, page * PAGE).map(([i, v]) => ({ ...card(i, v, total), ...(lately ? { lately: lately.get(i.id) || 0 } : {}) })),
      total: found.length, page, pages, types: TYPES, shelves: SHELVES, game: gameNow(),
    });
  }));

  r.get("/api/mods/mod/:id", member((rc) => {
    const { item, mine } = itemOf(rc);
    rc.json(200, {
      ...full(item, { inside: mine || rc.staff }), mine, staff: rc.staff, types: TYPES, shelves: SHELVES, kinds: REPORT_KINDS, game: gameNow(),
      ...(rc.staff ? { events: q.events.all(item.id).map((e) => ({ at: iso(e.at), who: e.who, name: nameOf(e.account_id), action: e.action, version: e.n, why: e.why })), barred: !!(item.owner_id && q.barred.get(item.owner_id)) } : {}),
    });
  }));

  r.get("/api/mods/picture/:id/:hash/:size", member((rc) => {
    const { item } = itemOf(rc);
    const p = q.picture.get(item.id, rc.params.hash);
    if (!p || !["large", "small"].includes(rc.params.size)) throw nothing();
    const small = rc.params.size === "small";
    rc.send(200, Buffer.from(small ? p.small : p.data), small ? "image/png" : p.type, {
      "Cache-Control": visible(item) ? "private, max-age=86400" : "private, no-store", "Content-Security-Policy": "default-src 'none'", "Cross-Origin-Resource-Policy": "same-origin",
    });
  }));

  r.post("/api/mods/mod/:id/report", member(async (rc) => {
    const { item, mine } = itemOf(rc);
    if (mine) throw bad("This is your own mod.");
    const b = await rc.body({ maxBytes: 16 * 1024 });
    if (!Object.hasOwn(REPORT_KINDS, b.kind)) throw bad("Choose what is wrong.");
    const what = text(b.text, "What is wrong", { min: 10, max: 2000 });
    if (q.openReport.get(item.id, rc.account.id)) throw new HttpError(409, "reported", "You have reported this mod already. We are looking at it.");
    limit("report", rc.account.id);
    q.addReport.run(item.id, q.current.get(item.id)?.n || null, rc.account.id, b.kind, what, now());
    rc.json(201, { ok: true });
  }));

  // ---- authors ---------------------------------------------------------------------------------------------------------------------------------------------------

  // also with the page closed, and with new terms not read yet: an author can always get at their own mods to hide or take them down
  r.get("/api/mods/mine", signedIn((rc) => {
    const total = counts(0);
    rc.json(200, { mods: q.mine.all(rc.account.id).map((i) => full(i, { inside: true }, total)), types: TYPES, shelves: SHELVES, barred: q.barred.get(rc.account.id)?.why || null, game: game().build });
  }, { always: true }));

  r.post("/api/mods/look", member(async (rc) => {
    const b = await rc.body(), store = address(b.store);
    const item = b.id === undefined ? null : q.item.get(number(b.id));
    if (b.id !== undefined && (!item || item.owner_id !== rc.account.id)) throw nothing();
    limit("look", rc.account.id);
    const m = await release(store, item);
    rc.json(200, { ok: !m.problems.length, store, problems: m.problems, more: m.more, files: m.files, bytes: m.bytes, replaces: m.replaces, name: m.name, label: m.version, notes: m.notes, key: m.key ? m.key.id : null });
  }));

  r.post("/api/mods/submit", member(async (rc) => {
    const a = rc.account;
    mayPublish(a);
    const b = await rc.body({ maxBytes: SUBMIT_BYTES });
    if (b.owns !== true) throw bad("Confirm that everything in it belongs to you.", "not_yours");
    const d = details(b), p = pictures(b.pictures);
    limit("look", a.id);
    const m = await release(d.store, null);
    refuse(m);
    const notes = text(b.notes === undefined ? m.notes : b.notes, "What is new", { max: 4000 });
    limit("submit", a.id);
    const id = tx(() => {
      if (q.sameName.get(m.key.text, m.name, 0)) throw bad("This mod is here already. Look under My mods."); // sent twice at the same moment
      const t = now();
      const mod = Number(q.addItem.run(a.id, d.title, d.summary, d.description, d.credits, d.type, d.shelf, d.page, d.store, d.made_for, d.works_to, t, t).lastInsertRowid);
      putPictures(mod, p);
      event({ id: mod }, putRelease(mod, m, notes, "waiting"), a, "maker", "submit", m.version);
      return mod;
    });
    log.info("mods.submit", { mod: id, user: a.username, files: m.files, bytes: m.bytes });
    rc.json(201, { ok: true, id });
  }));

  r.put("/api/mods/mod/:id", member(async (rc) => {
    const { item, mine } = itemOf(rc, { change: true });
    const d = details(await rc.body({ maxBytes: 64 * 1024 }));
    limit("edit", rc.account.id);
    const changed = Object.keys(d).filter((k) => item[k] !== d[k]);
    if (changed.length) {
      tx(() => {
        q.setItem.run(d.title, d.summary, d.description, d.credits, d.type, d.shelf, d.page, d.store, d.made_for, d.works_to, now(), item.id);
        event(item, null, rc.account, mine ? "maker" : "staff", "edit", changed.map((k) => (["title", "store", "page"].includes(k) ? k + " was " + item[k] : k)).join(", ").slice(0, 900));
      });
    }
    rc.json(200, { ok: true });
  }));

  r.put("/api/mods/mod/:id/pictures", member(async (rc) => {
    const { item, mine } = itemOf(rc, { change: true });
    const b = await rc.body({ maxBytes: SUBMIT_BYTES });
    const p = pictures(b.pictures, q.pictures.all(item.id).map((x) => q.picture.get(item.id, x.hash)));
    limit("edit", rc.account.id);
    tx(() => {
      putPictures(item.id, p);
      event(item, null, rc.account, mine ? "maker" : "staff", "pictures", p.length + " pictures");
    });
    rc.json(200, { ok: true, pictures: pictureViews(item) });
  }));

  // An update, a shadow patch or a roll back: to the site each is what lies at the mod's address now, newly signed. With the key and the
  // name a person approved it is out at once; else it waits for a person, and players keep what they have.
  r.post("/api/mods/mod/:id/release", member(async (rc) => {
    const { item } = itemOf(rc, { change: true, authorOnly: true });
    mayPublish(rc.account);
    if (item.state === "gone") throw new HttpError(409, "gone", "This mod was taken down.");
    const b = await rc.body({ maxBytes: 32 * 1024 });
    if (b.owns !== true) throw bad("Confirm that everything in it belongs to you.", "not_yours");
    limit("look", rc.account.id);
    const m = await release(item.store, item);
    refuse(m);
    const notes = text(b.notes === undefined ? m.notes : b.notes, "What is new", { max: 4000 });
    const madeFor = forGame(b.madeFor, "Made for"), worksTo = forGame(b.worksTo, "Works up to");
    limit("release", "m:" + item.id);
    const done = tx(() => {
      const is = q.item.get(item.id); // as it is now: reading the host took a while
      if (is.state === "gone") throw new HttpError(409, "gone", "This mod was taken down.");
      if (q.releases.all(item.id).some((x) => x.published >= m.published && x.state !== "returned" && x.state !== "withdrawn")) throw bad("This release is here already.");
      const known = !!is.author_text && is.author_key === m.key.text && is.author_name === m.name;
      for (const x of q.releases.all(item.id)) if (x.state === "waiting") q.decide.run("withdrawn", "A newer one was sent in.", null, now(), x.id);
      const n = putRelease(item.id, m, notes, known ? "out" : "waiting");
      if (b.madeFor !== undefined) q.setFor.run(madeFor, worksTo, item.id);
      if (known) q.touch.run(now(), now(), item.id);
      event(item, n, rc.account, "maker", known ? "release" : "submit", m.version);
      return { version: n, state: known ? "out" : "waiting" };
    });
    log.info("mods.release", { mod: item.id, ...done, user: rc.account.username, files: m.files });
    rc.json(201, { ok: true, ...done, label: m.version });
  }));

  function releaseOf(item, n) {
    const v = item ? q.release.get(item.id, number(n)) : null;
    if (!v) throw new HttpError(404, "not_found", "There is no such release.");
    return v;
  }
  // the files of a release, against the one before it or the one the game has (?since=)
  r.get("/api/mods/mod/:id/files/:n", member((rc) => {
    const { item, mine } = itemOf(rc), inside = mine || rc.staff, v = releaseOf(item, rc.params.n), since = number(rc.query.get("since") || "");
    if (v.state !== "out" && !inside) throw new HttpError(404, "not_found", "There is no such release.");
    const old = since && since !== v.n ? q.release.get(item.id, since) : null, before = old && old.state === "out" ? old : q.before.get(item.id, v.n);
    const have = game().paths;
    rc.json(200, { version: v.n, label: v.label, against: before ? { version: before.n, label: before.label } : null,
      files: fileList(before ? filesOf(before) : null, filesOf(v)).map((f) => (f.is !== "removed" && have.has(f.path.toLowerCase()) ? { ...f, game: true } : f)) });
  }));

  r.put("/api/mods/mod/:id/release/:n", member(async (rc) => {
    const { item } = itemOf(rc, { change: true, authorOnly: true });
    const v = releaseOf(item, rc.params.n), notes = text((await rc.body({ maxBytes: 32 * 1024 })).notes, "What is new", { max: 4000 });
    limit("edit", rc.account.id);
    q.setNotes.run(notes, v.id);
    event(item, v.n, rc.account, "maker", "edit", "what is new in " + v.label);
    rc.json(200, { ok: true });
  }));
  r.post("/api/mods/mod/:id/release/:n/withdraw", member(async (rc) => {
    const { item } = itemOf(rc, { change: true, authorOnly: true });
    const v = releaseOf(item, rc.params.n);
    if (v.state !== "waiting") throw new HttpError(409, "decided", "This release is not waiting any more.");
    q.decide.run("withdrawn", null, null, now(), v.id);
    event(item, v.n, rc.account, "maker", "withdraw", v.label);
    rc.json(200, { ok: true });
  }));

  // Hide, show and take down. What the staff did its author cannot undo.
  for (const [route, state] of [["hide", "hidden"], ["show", "shown"], ["takedown", "gone"]]) {
    r.post("/api/mods/mod/:id/" + route, signedIn(async (rc) => {
      const { item, mine } = itemOf(rc, { change: true });
      const b = await rc.body({ optional: true });
      // an admin's own mod is theirs as an author, unless the staff has acted on it
      const staff = !mine || (item.state_by === "staff" && rc.staff);
      if (!staff && item.state_by === "staff") throw new HttpError(403, "staff_did", "The HAVOC 9 team " + (item.state === "gone" ? "took this mod down" : "hid this mod") + ", so only the team can change that. Reason: " + item.state_why);
      if (item.state === state) return rc.json(200, { ok: true, state });
      if (state === "hidden" && item.state === "gone") throw new HttpError(409, "gone", "This mod was taken down.");
      if (state === "shown" && item.owner_id === null) throw new HttpError(409, "no_author", "Its author's account was deleted, so it cannot be listed.");
      if (state === "gone" && b.sure !== true) throw bad("This deletes the mod from every player's game. Say that you are sure.", "not_sure");
      let why = null;
      if (staff && state !== "shown") {
        why = text(b.why, "The reason", { min: 3, max: 120, line: true });
        if (!isGameText(why, 120)) throw bad("The reason is shown in the game: use plain letters, without \" % ; ^ \\ and $.");
      } else if (state === "gone") why = OWN_WORDS;
      tx(() => {
        q.setState.run(state, state === "shown" ? null : staff ? "staff" : "maker", why, state === "shown" ? null : now(), item.id);
        event(item, null, rc.account, staff ? "staff" : "maker", route, why);
        writeRemoved();
      });
      log.info("mods." + route, { mod: item.id, by: rc.account.username, staff });
      rc.json(200, { ok: true, state });
    }, { always: true }));
  }

  // ---- staff ---------------------------------------------------------------------------------------------------------------------------------------------------------

  const against = (v) => {
    const before = q.before.get(v.mod_id, v.n);
    return before ? { label: before.label, version: before.n, ...compare(filesOf(before), filesOf(v)) } : null;
  };
  r.get("/api/mods/staff/:view", admin((rc) => {
    const reports = q.reports.all(), claims = q.claims.all(), waiting = q.waiting.all(), total = counts(0);
    const of = (id) => { const i = id ? q.item.get(id) : null; return i ? { id: i.id, title: i.title, by: nameOf(i.owner_id), state: i.state } : null; };
    const done = (x) => (x.closed_at ? { at: iso(x.closed_at), by: nameOf(x.closed_by), outcome: x.outcome } : null);
    const few = (l) => ({ count: l.length, first: l.slice(0, 30) });
    const view = {
      waiting: () => waiting.map((w) => ({ mod: of(w.mod_id), release: releaseView(q.release.get(w.mod_id, w.n)), first: !q.item.get(w.mod_id).author_text })),
      releases: () => q.latest.all().map((w) => {
        const v = q.release.get(w.mod_id, w.n), d = against(v);
        return { mod: of(w.mod_id), release: releaseView(v), against: d ? { label: d.label, version: d.version, added: few(d.added), changed: few(d.changed), removed: few(d.removed) } : null };
      }),
      reports: () => reports.map((x) => ({ id: x.id, mod: of(x.mod_id), kind: x.kind, text: x.text, by: nameOf(x.account_id), created: iso(x.created_at), closed: done(x) })),
      claims: () => claims.map((x) => ({ id: x.id, mod: of(x.mod_id), about: x.about, work: x.work, contact: x.contact, created: iso(x.created_at), closed: done(x) })),
      all: () => q.items.all().map((i) => ({ ...card(i, q.current.get(i.id), total), stateBy: i.state_by, stateWhy: i.state_why })),
    };
    if (!Object.hasOwn(view, rc.params.view)) throw new HttpError(404, "not_found", "No such list.");
    rc.json(200, {
      open: open(), counts: { waiting: waiting.length, reports: reports.filter((x) => !x.closed_at).length, claims: claims.filter((x) => !x.closed_at).length },
      items: view[rc.params.view](), kinds: REPORT_KINDS,
    });
  }));

  const toSign = (item, v) => authorText({ mod: item.id, serial: item.author_serial + 1, name: v.name, key: publicKey(v.key) });
  r.get("/api/mods/review/:id/:n", admin((rc) => {
    const item = q.item.get(number(rc.params.id)), v = releaseOf(item, rc.params.n), have = game().paths, before = q.before.get(v.mod_id, v.n);
    rc.json(200, {
      mod: full(item, { inside: true }), release: releaseView(v), name: v.name, key: publicKey(v.key).id, first: !item.author_text, own: item.owner_id === rc.account.id, canApprove: !!keys.approval, here: !!keys.signer, check: looks.of(v.id),
      newKey: !!item.author_text && item.author_key !== v.key, newName: !!item.author_text && item.author_name !== v.name ? item.author_name : null,
      files: fileList(before ? filesOf(before) : null, filesOf(v)).map((f) => ({ ...f, game: f.is !== "removed" && have.has(f.path.toLowerCase()) })), against: against(v),
      // what the reviewer's own tool reads: it fetches the files, looks at each and signs text (bin/mods-key.js)
      sheet: { h9mods: 1, mod: item.id, version: v.n, title: gameText(item.title, 60), store: item.store, manifest: manifestOf(v), signature: v.signature, text: toSign(item, v) },
    });
  }));

  const fromHost = async (fn) => {
    try { return await fn(); } catch (e) {
      if (e instanceof StoreError) throw bad(e.message, "host");
      throw e;
    }
  };
  r.get("/api/mods/review/:id/:n/check", admin((rc) => rc.json(200, { check: looks.of(releaseOf(q.item.get(number(rc.params.id)), rc.params.n).id) })));
  r.post("/api/mods/review/:id/:n/check", admin(async (rc) => {
    const item = q.item.get(number(rc.params.id)), v = releaseOf(item, rc.params.n);
    if (v.state !== "waiting") throw new HttpError(409, "decided", "Somebody has decided about this release already.");
    await fromHost(async () => looks.start(v.id, item.store, filesOf(v)));
    rc.json(200, { check: looks.of(v.id) });
  }));
  r.get("/api/mods/review/:id/:n/files", auth.requireRole("admin", async (req, res, rc) => {
    const item = q.item.get(number(rc.params.id)), v = releaseOf(item, rc.params.n);
    if (!looks.passed(v.id)) throw new HttpError(409, "not_checked", "Check every file first.");
    await fromHost(() => looks.zip(v.id, item.store, filesOf(v), "mod-" + item.id + "-" + v.n, res));
  }));

  r.post("/api/mods/review/:id/:n", admin(async (rc) => {
    const b = await rc.body({ maxBytes: 16 * 1024 });
    const item = q.item.get(number(rc.params.id)), v = releaseOf(item, rc.params.n);
    const next = Object.hasOwn({ approve: 1, return: 1, block: 1 }, b.action) ? { approve: "out", return: "returned", block: "blocked" }[b.action] : null;
    if (!next) throw bad("Choose what to do with it.");
    if (v.state !== (b.action === "block" ? "out" : "waiting")) throw new HttpError(409, "decided", "Somebody has decided about this release already.");
    let signed = null, why = null;
    if (b.action === "approve") {
      if (!keys.approval) throw new HttpError(503, "no_key", "Approving does not work at the moment: the log of the service says why (mods.keys).");
      if (item.owner_id === rc.account.id && settings.approveOwn === false) throw new HttpError(403, "own_mod", "Somebody else must approve your own mod.");
      if (keys.signer && !b.approval) {
        if (!looks.passed(v.id)) throw new HttpError(409, "not_checked", "Check every file first.");
      }
      const said = toSign(item, v);
      signed = keys.signer && !b.approval ? sign(said, keys.signer) : said + String(b.approval || "").replace(/\r/g, "").trim().split("\n").pop() + "\n";
      if (!verify(signed, said, keys.approval)) throw bad("This is not the signature of the approval key for this mod.", "bad_signature");
    } else why = text(b.why, "The reason", { min: 3, max: 1000 });
    tx(() => {
      q.decide.run(next, why, rc.account.id, now(), v.id);
      if (signed) {
        q.setAuthor.run(v.key, v.name, item.author_serial + 1, signed, item.id);
        q.touch.run(now(), now(), item.id);
      }
      event(item, v.n, rc.account, "staff", b.action, why || v.label);
    });
    if (b.action !== "block") looks.forget(v.id);
    log.info("mods.review", { mod: item.id, version: v.n, action: b.action, by: rc.account.username });
    rc.json(200, { ok: true, state: next });
  }));

  for (const [what, query] of [["reports", q.closeReport], ["claims", q.closeClaim]]) {
    r.post("/api/mods/" + what + "/:id/close", admin(async (rc) => {
      const outcome = text((await rc.body()).outcome, "What was done", { min: 2, max: 500, line: true });
      if (!query.run(now(), rc.account.id, outcome, number(rc.params.id)).changes) throw new HttpError(404, "not_found", "It is closed already.");
      audit.record({ actor: rc.account, action: "mods." + what.slice(0, -1) + ".close", subject: what.slice(0, -1) + " " + rc.params.id, detail: outcome });
      rc.json(200, { ok: true });
    }));
  }

  // spam: gone, not closed
  r.post("/api/mods/claims/:id/delete", admin((rc) => {
    if (!q.dropClaim.run(number(rc.params.id)).changes) throw new HttpError(404, "not_found", "It is gone already.");
    audit.record({ actor: rc.account, action: "mods.claim.delete", subject: "claim " + rc.params.id, detail: "spam" });
    rc.json(200, { ok: true });
  }));

  r.post("/api/mods/bar", admin(async (rc) => {
    const b = await rc.body(), a = accounts.getByUsername(String(b.username || ""));
    if (!a) throw new HttpError(404, "not_found", "There is no such account.");
    if (typeof b.barred !== "boolean") throw bad("barred must be true or false.");
    const why = b.barred ? text(b.why, "The reason", { min: 3, max: 300, line: true }) : null;
    if (b.barred) q.bar.run(a.id, now(), rc.account.id, why);
    else q.unbar.run(a.id);
    audit.record({ actor: rc.account, action: b.barred ? "mods.bar" : "mods.unbar", target: a, detail: why });
    rc.json(200, { ok: true });
  }));

  // ---- accounts that are deleted -----------------------------------------------------------------------------------------------------------------------------------------

  // Their mods leave the list and stay with who has them. The event comes just before the account's row goes; an account that was deleted
  // while this service was off is found at the start.
  const orphan = (id) => tx(() => {
    for (const item of q.mine.all(id)) {
      q.orphan.run(item.id);
      if (item.state === "shown") q.setState.run("hidden", "staff", "the account of its author was deleted", now(), item.id);
      for (const v of q.releases.all(item.id)) if (v.state === "waiting") q.decide.run("withdrawn", "The account of its author was deleted.", null, now(), v.id);
      event({ id: item.id }, null, null, "site", "hide", "the account of its author was deleted");
    }
  });
  const onDeleted = (e) => {
    try { orphan(e.id); } catch (err) { log.error("mods.orphan", { error: err.message }); }
  };
  ctx.events.on("account-deleted", onDeleted);
  for (const { id } of q.owned.all()) if (!accounts.getById(id)) orphan(id);
  writeRemoved();
  if (!keys.approval || !keys.list) log.info("mods.keys", { approval: !!keys.approval, list: !!keys.list });
  return {
    stop() {
      ctx.events.off("account-deleted", onDeleted);
      visits.stop();
      goldmine.fresh.stop();
      looks.stop();
    },
  };
}

let running = null;
export default {
  name: "mods",
  migrations: MIGRATIONS,
  async setup(ctx) { running = createMods(ctx); },
  async stop() { running?.stop(); running = null; },
};
