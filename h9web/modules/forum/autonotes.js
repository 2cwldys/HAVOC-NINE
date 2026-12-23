// The patch notes that come with a delivery. tools\player-notes.mjs writes notes\<version>.json from the commits; the forum module's code
// carries them to the server. With the switch on (admin panel, PATCH NOTES), patchnotes.js puts the entry of a version on the downloads
// page as soon as the site hands that version out, and brings it up to date with a later delivery of the same version.
//
// An entry that a person wrote or changed is never touched, and one that a person removed does not come back: only what was put there from
// here, and still reads exactly so, is replaced. The switch is off until an admin turns it on.

import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { fileURLToPath } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const NOTES_FOLDER = path.join(HERE, "notes");
// on the server h9web\ and site\ lie side by side; a delivery writes the build it handed out here (vps\windows\receive-deploy.ps1)
export const BUILD_FILE = path.resolve(HERE, "..", "..", "..", "site", "downloads", ".build");
const BUILD_RE = /^\d{1,3}(\.\d{1,3}){1,2}$/;
// the notes of a build, or of a patch it got since, which has a letter: 1.75, 1.75a, 1.75b (tools\patch-letter.mjs)
const NOTES_RE = /^\d{1,3}(\.\d{1,3}){1,2}[a-z]?$/;
const letterOf = (v) => (/[a-z]$/.exec(String(v)) || [""])[0];

/** -1, 0 or 1, by number parts, then by the letter: 1.75 is newer than 1.9, 1.75a newer than 1.75. */
export function compareBuilds(a, b) {
  const parts = (v) => String(v).replace(/[a-z]$/, "").split(".").map(Number), x = parts(a), y = parts(b);
  for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) < (y[i] || 0) ? -1 : 1;
  const p = letterOf(a), q = letterOf(b);
  return p === q ? 0 : p < q ? -1 : 1;
}

const print = (e) => crypto.createHash("sha256").update(JSON.stringify([e.version, e.date, e.kind, e.title, e.body])).digest("hex");

/**
 * The page with the entries that came with the delivery: { page, seen, changed: [versions] }, or null when nothing changes.
 * seen: what was put on the page from here before, { version: its print }.
 */
export function merge(page, seen, files, build, today) {
  const entries = page.entries.slice(), next = { ...seen }, changed = [];
  for (const f of files) {
    if (compareBuilds(f.version, build) > 0) continue; // not handed out yet
    const at = entries.findIndex((e) => e.version === f.version), known = Object.hasOwn(seen, f.version);
    if (at >= 0 ? !known || print(entries[at]) !== seen[f.version] : known) continue; // a person's
    const entry = { version: f.version, date: f.date || (at >= 0 ? entries[at].date : today), kind: letterOf(f.version) ? "hotfix" : "release", title: f.title, body: f.body };
    if (at >= 0 && print(entry) === seen[f.version]) continue;
    if (at >= 0) entries[at] = entry;
    else {
      const before = entries.findIndex((e) => NOTES_RE.test(e.version) && compareBuilds(e.version, f.version) < 0);
      entries.splice(before < 0 ? entries.length : before, 0, entry);
    }
    next[f.version] = print(entry);
    changed.push(f.version);
  }
  return changed.length ? { page: { ...page, entries }, seen: next, changed } : null;
}

/** cleanLine, cleanText: how the page cleans what an editor sends, so that a print is of what is kept. */
export function createAutoNotes({ folder = NOTES_FOLDER, buildFile = BUILD_FILE, cleanLine, cleanText, log }) {
  let stamp = "", files = [];

  /** The version the site hands out, or null. A patch's letter is in release.json beside the build's file, for that build. */
  function build() {
    let text = "";
    try {
      text = fs.readFileSync(buildFile, "utf8").split("\n")[0].trim();
    } catch (e) {
      return null;
    }
    if (!BUILD_RE.test(text)) return null;
    try {
      const r = JSON.parse(fs.readFileSync(path.join(path.dirname(buildFile), "release.json"), "utf8"));
      if (r.build === text && typeof r.patch === "string" && /^[a-z]$/.test(r.patch)) return text + r.patch;
    } catch (e) { /* no patch with a letter */ }
    return text;
  }

  /** The notes that came with the delivery, read again when a file changed. */
  function read() {
    let names = [];
    try {
      names = fs.readdirSync(folder).filter((n) => n.endsWith(".json") && NOTES_RE.test(n.slice(0, -5))).sort();
      const now = names.map((n) => { const st = fs.statSync(path.join(folder, n)); return n + ":" + st.mtimeMs + ":" + st.size; }).join("|");
      if (now === stamp) return files;
      stamp = now;
    } catch (e) {
      return [];
    }
    files = [];
    for (const n of names) {
      try {
        const f = JSON.parse(fs.readFileSync(path.join(folder, n), "utf8"));
        if (f.version !== n.slice(0, -5) || typeof f.body !== "string" || !f.body) throw new Error("not notes of " + n.slice(0, -5));
        files.push({ version: f.version, date: typeof f.date === "string" ? f.date : "", title: typeof f.title === "string" ? cleanLine(f.title) : "", body: cleanText(f.body) });
      } catch (e) {
        log?.warn("forum.autonotes_unreadable", { file: n, error: e.message });
      }
    }
    return files;
  }

  return { build, read };
}
