// The terms of service: which version is in force, and who said yes to which, and when (the table account_terms, lib/db.js).
//
// The text is one page, havoc9.org/terms/index.html, and names its version. Changed in a way that matters: raise the version there
// and TERMS_VERSION here (h9web/test/terms.test.js holds the two together). Everybody is then asked again where they next need it:
// today that is the mods page (modules/mods, through ctx.terms).
//
// A new account says yes at sign-up (lib/api.js), which stores it with the account or makes neither. An older account is not asked
// for it anywhere but there, and signs in and plays as before. An account made with bin/h9web-admin.js has said yes to nothing yet:
// nobody can do that for somebody else.

// The pages that show the text (the mods page, also in the game's window, and sign-up) get it from GET /api/terms: Cloudflare's human check stands
// before /terms/, the game's window cannot pass it, and a pass in a browser is over after a while (docs/DEPLOY_CLOUDFLARE.txt, section 9).

import fs from "node:fs";
import path from "node:path";
import { HttpError } from "./http.js";

export const TERMS_VERSION = 1;

export function createTerms({ db }) {
  const has = db.prepare("SELECT 1 FROM account_terms WHERE account_id = ? AND version = ?");
  const add = db.prepare("INSERT OR IGNORE INTO account_terms (account_id, version, at) VALUES (?, ?, ?)");
  return Object.freeze({
    version: TERMS_VERSION,
    agreed: (accountId) => !!has.get(accountId, TERMS_VERSION),
    agree: (accountId, at = Math.floor(Date.now() / 1000)) => { add.run(accountId, TERMS_VERSION, at); },
  });
}

/** The article of the terms page as it lies in the site's folder, { version, html }, or null: there is none, or it is of another version than this service asks for. */
export function termsText(dirs) {
  for (const dir of dirs) {
    let page;
    try { page = fs.readFileSync(path.join(dir, "terms", "index.html"), "utf8"); } catch (e) { continue; }
    const from = page.indexOf('<article class="legal" id="terms" data-version="' + TERMS_VERSION + '">'), to = page.indexOf("</article>", from);
    return from < 0 || to < 0 ? null : { version: TERMS_VERSION, html: page.slice(from, to + 10) };
  }
  return null;
}

// the site's folder beside this service: as vps/ lays it out, in a checkout, and on the Linux host
const HOME = path.join(import.meta.dirname, "..", "..");
const SITE_DIRS = [path.join(HOME, "site"), path.join(HOME, "havoc9.org"), "/var/www/havoc9.org"];

export function registerTermsRoute(router, { dirs = SITE_DIRS } = {}) {
  router.get("/api/terms", async (req, res, rc) => {
    const text = termsText(dirs);
    if (!text) throw new HttpError(503, "no_terms", "The terms are being updated. Try again in a minute.");
    rc.json(200, text, { "Cache-Control": "no-cache" });
  });
}

// What a sign-up sends as "terms": the version of the text that was agreed to. A page from before that step sends nothing, and shows the message
// it gets here as it is, so the message says what to do about it.
export function checkTerms(given) {
  if (given === TERMS_VERSION) return;
  if (Number.isInteger(given) && given > 0) {
    throw new HttpError(400, "old_terms", "The terms of service have changed. Load this page again and read them before you create an account.");
  }
  throw new HttpError(400, "terms_required", "To create an account you have to read and agree to the terms of service (havoc9.org/terms). " +
    "This page did not show them? Then your browser has an old copy of it: load it again (Ctrl+F5).");
}
