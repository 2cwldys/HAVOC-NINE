// The Model Goldmine in the game's Browse Content (docs/GOLDMINE.txt, section 5): the player picks models on /mods/models/ and the game installs
// them the way it installs any mod.
//
// The game holds 256 mods at most and the goldmine has far more models than that, so all of it is one mod to the game, with a number of its own
// (ID) that no listing ever reaches. What is in that mod is what this account picked: each change of the picks is a release of it, made here and
// signed with a key of its own. A release's number is the time it was made, so a later one is newer in every game. The files themselves come
// from The Specialists Archive's repository on GitHub, by their SHA-256; none is stored here.
//
// New models of the archive come on top (goldminenew.js).
//
// goldmine.json (tools/goldmine/catalog.py): { store, commit, models: [[name, [[path, size, sha256], ...], 1?]] }
//   after a SHA-256: the file's path in the archive, when it is not the one it is installed at
//   1 at the end: the game comes with a model of that name, so this one is not installed

import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";
import crypto from "node:crypto";
import { fileURLToPath } from "node:url";
import { authorText, publicOf, sign } from "./signed.js";
import { sha256 } from "./rules.js";
import { createNew } from "./goldminenew.js";
import { hiddenNames, openMarks } from "./goldminemarks.js";

export const ID = 2000000000;
const KEEP = 30; // releases of one account; a second PC may still have an old one
const HERE = path.dirname(fileURLToPath(import.meta.url));

export function createGoldmine({ db, dataDir, keys, settings, log, now, get }) {
  const catalog = JSON.parse(fs.readFileSync(path.join(HERE, "goldmine.json"), "utf8"));
  const fresh = createNew({ dir: path.join(dataDir, "goldmine-new"), store: catalog.store, get, log, every: settings.goldmineNew === false ? 0 : undefined });

  // The models of the release and the new ones. One that is new there and here already, with the same file, is no longer new; two may not take
  // the same path, or the game would refuse all of them.
  let merged = null;
  function all() {
    const list = fresh.list();
    if (merged?.of === list) return merged;
    const byName = new Map(catalog.models.map((m) => [m[0], m])), news = [];
    const at = new Map(catalog.models.flatMap((m) => m[1].map((f) => [f[0].toLowerCase(), m[0]])));
    for (const m of list.models) {
      const [name, , , , , , files, note] = m, was = byName.get(name);
      if (was && was[1][0][2] === files[0][2]) continue;
      const free = files.every((f) => (at.get(f[0].toLowerCase()) ?? name) === name);
      if (free && !note) for (const f of files) at.set(f[0].toLowerCase(), name);
      byName.set(name, [name, files, ...(note || !free ? [note || 2] : [])]);
      news.push(m.slice(0, 6));
    }
    return (merged = { of: list, byName, models: [...byName.values()], news });
  }
  const preview = fs.readFileSync(path.join(HERE, "goldmine.png")).toString("base64");
  const q = {
    one: db.prepare("SELECT picks FROM mods_goldmine WHERE account_id = ? AND version = ?"),
    last: db.prepare("SELECT coalesce(max(version), 0) AS v FROM mods_goldmine WHERE account_id = ?"),
    list: db.prepare("SELECT version, picks FROM mods_goldmine WHERE account_id = ? ORDER BY version DESC LIMIT 10"),
    add: db.prepare("INSERT INTO mods_goldmine (account_id, version, picks) VALUES (?, ?, ?)"),
    prune: db.prepare("DELETE FROM mods_goldmine WHERE account_id = ? AND version <> ? AND version NOT IN (SELECT version FROM mods_goldmine WHERE account_id = ? ORDER BY version DESC LIMIT ?)"),
  };

  // ---- the key that signs these releases, made at the first start. Another one later does no harm: the AUTHOR text names it ----

  let key = null;
  const file = path.join(dataDir, "goldmine-key.pem");
  try {
    fs.mkdirSync(dataDir, { recursive: true });
    try {
      // wx: never over one that is there
      fs.writeFileSync(file, crypto.generateKeyPairSync("ed25519").privateKey.export({ format: "pem", type: "pkcs8" }), { mode: 0o600, flag: "wx" });
    } catch (e) {
      if (e.code !== "EEXIST") throw e;
    }
    key = crypto.createPrivateKey(fs.readFileSync(file));
  } catch (e) {
    log.error("mods.goldmine_key", { error: e.message });
  }
  const pub = key && publicOf(key);

  // ---- models the owner has hidden on this server since (bin/goldmine.js) ----

  const marksFile = settings.goldmineMarks || [path.join(HERE, "..", "..", "..", "site"), "/var/www/havoc9.org"].map((d) => path.join(d, "goldmine", "goldmine-marks.json")).find((f) => fs.existsSync(path.dirname(f)));
  // in lower case: those marked "hide", and the names in goldmine-hidden.txt beside the marks
  function hidden() {
    const names = new Set(hiddenNames(siteFile("goldmine-hidden.txt")));
    try {
      for (const [name, word] of Object.entries(JSON.parse(fs.readFileSync(marksFile, "utf8")).marks)) if (word === "hide") names.add(name.toLowerCase());
    } catch (e) {
      if (marksFile && e.code !== "ENOENT") log.warn("mods.goldmine_marks", { error: e.message });
    }
    return names;
  }
  /** The page's own list, the marks or the hidden names, as they lie in the site's folder; null when there is none. */
  function siteFile(name) {
    try { return marksFile ? fs.readFileSync(path.join(path.dirname(marksFile), name)) : null; } catch (e) { return null; }
  }
  /** The page's admin buttons: { name, hidden } or { name, nsfw }. Returns what is so now, as openMarks().now(); null: no such model. */
  function mark({ name, hidden: hide, nsfw }) {
    const marks = openMarks(path.dirname(marksFile), all().news), m = marks.models.find((x) => x[0] === name);
    if (!m) return null;
    if (typeof hide === "boolean") marks.hide(m, hide);
    if (typeof nsfw === "boolean") marks.nsfw(m, nsfw);
    return marks.now(m);
  }
  const offered = (m, gone) => !!m && !m[2] && !gone.has(m[0].toLowerCase());

  /** The models of a release of this account, without those that are not offered any more; null when it has no such release. */
  function picked(account, version) {
    const row = q.one.get(account.id, version);
    if (!row) return null;
    const gone = hidden(), { byName } = all();
    return JSON.parse(zlib.inflateSync(row.picks).toString()).map((n) => byName.get(n)).filter((m) => offered(m, gone));
  }
  const title = (n) => "Model goldmine (" + n + (n === 1 ? " model)" : " models)");
  const label = (version) => new Date(version * 1000).toISOString().slice(0, 16).replace("T", " ");

  return {
    fresh, siteFile, mark,
    get marked() { return !!marksFile; },
    /** For the page: the models it does not have yet, as rows of its models.json. */
    news: () => ({ commit: fresh.list().commit, models: all().news }),
    get ready() { return !!(key && keys.signer); },
    /** For the page. own: the models the game comes with; no: those it cannot install; bytes: what all the others take; known is false when the game's release is not one of this account (it was picked with another). */
    state(account, version) {
      const list = version ? picked(account, version) : [];
      const gone = hidden(), { models } = all(), sizes = new Map(models.filter((m) => offered(m, gone)).flatMap((m) => m[1]).map(([, size, sha]) => [sha, size]));
      return { id: ID, own: models.filter((m) => m[2] === 1).map((m) => m[0]), no: models.filter((m) => m[2] === 2).map((m) => m[0]), known: !!list, have: (list || []).map((m) => m[0]), bytes: [...sizes.values()].reduce((a, b) => a + b, 0) };
    },
    /**
     * A new release: that of the version `from` with some models more and some less. add: names, or "all". Returns { version }, { same: true }
     * when nothing would change, { empty: true } when no model would be left, { unknown: name }.
     */
    pick(account, { from, add, remove }) {
      const gone = hidden(), { byName, models } = all(), was = new Set((from && picked(account, from) || []).map((m) => m[0])), is = new Set(was);
      if (add === "all") for (const m of models) { if (offered(m, gone)) is.add(m[0]); }
      else {
        for (const name of add) {
          const m = byName.get(name);
          if (!offered(m, gone)) return { unknown: name };
          is.add(m[0]);
        }
      }
      for (const name of remove) is.delete(name);
      if (!is.size) return { empty: true };
      if (is.size === was.size && [...is].every((n) => was.has(n))) return { same: true };
      const version = Math.max(now(), q.last.get(account.id).v + 1, from + 1);
      q.add.run(account.id, version, zlib.deflateSync(JSON.stringify([...is].sort())));
      q.prune.run(account.id, from, account.id, KEEP);
      return { version };
    },
    /** What the game asks for before it installs, or null. */
    package(account, version) {
      const list = picked(account, version);
      if (!list || !list.length) return null;
      const name = title(list.length);
      const files = list.flatMap((m) => m[1]).map(([p, size, sha]) => ({ path: p, sha256: sha, size })).sort((a, b) => (a.path < b.path ? -1 : 1));
      const manifest = JSON.stringify({ format: 1, name, version: label(version), published: new Date(version * 1000).toISOString().replace(".000", ""), files }) + "\n";
      const signature = JSON.stringify({ format: 1, alg: "ed25519", key: "ed25519:" + pub.text, manifest_sha256: sha256(Buffer.from(manifest)), signature: crypto.sign(null, Buffer.from(manifest), key).toString("base64") }) + "\n";
      return { store: catalog.store, author: sign(authorText({ mod: ID, serial: 1, name, key: pub }), keys.signer), manifest, signature, title: name, by: "The Specialists Archive", preview };
    },
    releases: (account) => q.list.all(account.id).map((r) => ({ version: r.version, label: label(r.version), date: new Date(r.version * 1000).toISOString() })),
  };
}
