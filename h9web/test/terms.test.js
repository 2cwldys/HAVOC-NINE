// The terms of service (lib/terms.js): the step at sign-up, what is stored, and the one copy of the text.
import { describe, test, before, after } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";
import { DatabaseSync } from "node:sqlite";
import { startApp, request, signup } from "./helpers.js";
import { TERMS_VERSION, termsText } from "../lib/terms.js";
import { CORE_MIGRATIONS } from "../lib/db.js";

const SITE = path.join(import.meta.dirname, "..", "..", "havoc9.org");
const read = (p) => fs.readFileSync(path.join(SITE, p), "utf8");
const PW = "correct horse battery staple";
const ROOMY = { max: 100000, windowSeconds: 60, blockSeconds: 1, maxBlockSeconds: 1 };

describe("the terms of service at sign-up", () => {
  let t;
  before(async () => { t = await startApp({ limits: { signupPerIp: { max: 2, windowSeconds: 60, blockSeconds: 60, maxBlockSeconds: 60 } } }); });
  after(() => t.close());
  const make = (body) => request(t.base, "POST", "/api/signup", { body: { username: "Trinity", password: PW, ...body } });
  const stored = (name) => t.app.db.prepare("SELECT version, at FROM account_terms WHERE account_id = (SELECT id FROM accounts WHERE username = ?)").all(name).map((r) => ({ ...r }));

  test("without a yes there is no account, and the message says what to do, also on a page from before that step", async () => {
    for (const terms of [undefined, null, false, true, 0, "", "1", -1, 1.5, [1], {}]) {
      const r = await make({ terms });
      assert.deepEqual([r.status, r.json.error], [400, "terms_required"], JSON.stringify(terms));
      assert.match(r.json.message, /read and agree to the terms of service/);
      assert.match(r.json.message, /load it again/);
      assert.equal(r.setCookie.length, 0);
    }
    const r = await make({ terms: TERMS_VERSION + 1 });
    assert.deepEqual([r.status, r.json.error], [400, "old_terms"]);
    assert.equal(t.app.accounts.getByUsername("Trinity"), null);
  });

  test("with it: the account, its version and the time; the refused tries above cost none of the hour's sign-ups", async () => {
    const from = Math.floor(Date.now() / 1000), r = await make({ terms: TERMS_VERSION });
    assert.equal(r.status, 201, r.text);
    const [row] = stored("Trinity");
    assert.equal(row.version, TERMS_VERSION);
    assert.ok(row.at >= from && row.at <= from + 5);
  });

  test("the yes cannot be stored: no account either", async () => {
    t.app.db.exec("CREATE TRIGGER no_terms BEFORE INSERT ON account_terms BEGIN SELECT RAISE(ABORT, 'full'); END");
    try {
      assert.equal((await make({ username: "Morpheus", terms: TERMS_VERSION })).status, 500);
      assert.equal(t.app.accounts.getByUsername("Morpheus"), null);
    } finally {
      t.app.db.exec("DROP TRIGGER no_terms");
    }
  });

  test("an account from before that step signs in as ever, with no yes kept; deleted, its yes goes too", async () => {
    await t.app.accounts.create("Oldhand", PW);
    assert.deepEqual(stored("Oldhand"), []);
    assert.equal((await request(t.base, "POST", "/api/login", { body: { username: "Oldhand", password: PW } })).status, 200);
    t.app.accounts.remove(t.app.accounts.getByUsername("Trinity").id);
    assert.equal(t.app.db.prepare("SELECT count(*) AS n FROM account_terms").get().n, 0);
  });

  test("a yes a test database of the mods page kept in its own table is taken along", () => {
    const db = new DatabaseSync(":memory:");
    for (const m of CORE_MIGRATIONS.filter((x) => x.version < 4)) m.up(db);
    db.exec("INSERT INTO accounts (uid, username, username_key, username_skeleton, pass_hash, role, created_at, password_changed_at) VALUES (x'00', 'A', 'a', 'a', 'x', 'user', 1, 1)");
    db.exec("CREATE TABLE mods_terms (account_id INTEGER, version INTEGER, at INTEGER); INSERT INTO mods_terms VALUES (1, 1, 77)");
    CORE_MIGRATIONS.find((x) => x.version === 4).up(db);
    assert.deepEqual({ ...db.prepare("SELECT * FROM account_terms").get() }, { account_id: 1, version: 1, at: 77 });
    db.close();
  });
});

describe("the terms of service on the pages", () => {
  test("one copy of the text; the page and the service name one version", () => {
    const html = read("terms/index.html");
    assert.match(html, new RegExp('<article class="legal" id="terms" data-version="' + TERMS_VERSION + '">'));
    assert.ok(html.includes("HAVOC 9 terms of service (version " + TERMS_VERSION + ")"));
    assert.deepEqual([...html.matchAll(/<h3>(\d)\. /g)].map((m) => m[1]), ["1", "2", "3", "4", "5", "6", "7", "8"]);
    assert.match(html, /HAVOC 9 team\. HAVOC 9 is not affiliated with, endorsed by or sponsored by Valve Corporation or its affiliates\. Valve and Half-Life are trademarks of Valve Corporation\. Reach us/);
    const copies = fs.readdirSync(SITE, { recursive: true }).map(String).filter((f) => /\.(html|js)$/.test(f) && read(f).includes("You are responsible for what is done with your account."));
    assert.deepEqual(copies.map((f) => f.replace(/\\/g, "/")), ["terms/index.html"]);
  });

  test("GET /api/terms gives the page's article, to anybody; the pages ask for that, not for a page behind Cloudflare's human check", async () => {
    const t = await startApp();
    try {
      const r = await request(t.base, "GET", "/api/terms", { origin: null });
      assert.equal(r.status, 200);
      assert.equal(r.json.version, TERMS_VERSION);
      assert.ok(read("terms/index.html").includes(r.json.html));
      assert.ok(r.json.html.startsWith('<article class="legal" id="terms"') && r.json.html.endsWith("</article>"));
    } finally {
      await t.close();
    }
    const dir = fs.mkdtempSync(path.join(t.dir, "..", "h9terms-"));
    try {
      assert.equal(termsText([dir]), null);
      fs.mkdirSync(path.join(dir, "terms"));
      fs.writeFileSync(path.join(dir, "terms", "index.html"), read("terms/index.html").replace('data-version="' + TERMS_VERSION + '"', 'data-version="' + (TERMS_VERSION + 1) + '"'));
      assert.equal(termsText([dir, SITE]), null); // the site is ahead of the service: not a text that nobody can say yes to
    } finally {
      fs.rmSync(dir, { recursive: true, force: true });
    }
    for (const f of ["mods/mods.js", "account/forms.js"]) {
      assert.match(read(f), /api\/terms"/, f);
      assert.doesNotMatch(read(f), /fetch\([^)]*terms\/index|patient\([^)]*terms\/index/, f);
    }
  });

  test("every footer that links to the privacy page links to the terms", () => {
    const pages = fs.readdirSync(SITE, { recursive: true }).map(String).filter((f) => f.endsWith(".html")).filter((f) => /<p class="footer-copy"><a href="[./]*privacy\/index\.html">/.test(read(f)));
    assert.ok(pages.length >= 20, String(pages.length));
    for (const f of pages) {
      const m = /<a href="([./]*)privacy\/index\.html">Privacy<\/a> &middot; <a href="([./]*)terms\/index\.html">Terms<\/a>/.exec(read(f));
      assert.ok(m && m[1] === m[2], f);
      assert.ok(fs.existsSync(path.join(SITE, path.dirname(f), m[2], "terms", "index.html")), f);
    }
  });

  // the sign-up form's script, with a page made of a few objects
  function page({ step = true, height = 3000, answer = { status: 201, data: { ok: true } } } = {}) {
    const calls = [], ids = {}, past = { entries: 1 };
    const node = (id, more) => (ids[id] = { id, on: {}, hidden: false, disabled: false, textContent: "", focused: 0, addEventListener(n, fn) { this.on[n] = fn; }, focus() { this.focused++; }, scrollIntoView() {}, ...more });
    const values = { username: "", password: "", password2: "" };
    const field = (n) => ({ get value() { return values[n]; }, focus() {} });
    const form = node("signupForm", { elements: { username: field("username"), password: field("password"), password2: field("password2") }, querySelectorAll: () => [], reset() { for (const k in values) values[k] = ""; } });
    node("formError");
    if (step) {
      node("signupBox"); node("signupNote", { hidden: true }); node("termsStep", { hidden: true }); node("termsSay"); node("termsYes", { disabled: true }); node("termsNo");
      node("termsRead", { scrollTop: 0, clientHeight: 400, scrollHeight: height, replaceChildren() {} });
    }
    const text = { dataset: { version: String(TERMS_VERSION) }, querySelectorAll: () => [] };
    const w = {
      ids, values, calls, past, on: {}, terms: true, location: { href: "https://havoc9.org/account/signup/", search: "", origin: "https://havoc9.org" },
      fill: (o) => Object.assign(values, { username: "Trinity", password: PW, password2: PW }, o),
      submit: () => form.on.submit({ preventDefault() {} }),
      scroll(to) { ids.termsRead.scrollTop = to; ids.termsRead.on.scroll(); },
      agree: () => ids.termsYes.on.click(), refuse: () => ids.termsNo.on.click(),
      back() { past.entries--; w.on.popstate(); },
      at: () => (ids.termsStep.hidden ? "form" : "terms"),
    };
    const history = { pushState() { past.entries++; }, back: () => w.back() };
    const window = { scrollTo() {}, addEventListener: (n, fn) => { w.on[n] = fn; } };
    const document = { currentScript: { src: "https://havoc9.org/account/forms.js" }, getElementById: (id) => ids[id] || null, querySelectorAll: () => [], importNode: (n) => n, createElement: () => ({}) };
    const fetch = async (url, o) => {
      calls.push({ url: String(url), method: (o && o.method) || "GET", body: o && o.body ? JSON.parse(o.body) : null });
      if (/terms/.test(url)) return { ok: w.terms && String(url) === "https://havoc9.org/api/terms", json: async () => ({ version: TERMS_VERSION, html: "" }) };
      return { status: answer.status, json: async () => answer.data };
    };
    vm.runInNewContext(read("account/forms.js"), { document, window, history, location: w.location, fetch, URL, URLSearchParams, console, DOMParser: class { parseFromString() { return { getElementById: () => text }; } } });
    w.posts = () => calls.filter((c) => c.method === "POST");
    return w;
  }

  test("Create account opens the terms and sends nothing; I agree opens at the text's end, and makes the account", async () => {
    const p = page();
    p.fill({ password2: "another one altogether" });
    await p.submit();
    assert.equal(p.at(), "form");
    assert.equal(p.calls.length, 0);
    p.fill();
    await p.submit();
    assert.deepEqual([p.at(), p.ids.termsYes.disabled, p.ids.termsSay.textContent, p.ids.signupBox.hidden, p.ids.termsRead.focused], ["terms", true, "Scroll to the end to agree", true, 1]);
    p.scroll(2500);
    await p.agree(); // a press the page did not mean to allow
    assert.deepEqual([p.ids.termsYes.disabled, p.posts().length], [true, 0]);
    p.scroll(2592.4); // 7.6 pixels short of the end, as with a large zoom
    assert.equal(p.ids.termsYes.disabled, false);
    p.scroll(0);
    assert.equal(p.ids.termsYes.disabled, false);
    await p.agree();
    assert.deepEqual(p.posts().map((c) => c.body), [{ username: "Trinity", password: PW, terms: TERMS_VERSION }]);
    assert.equal(p.location.href, "https://havoc9.org/account/");
  });

  test("a text that fits its box can be agreed to at once", async () => {
    const p = page({ height: 400 });
    p.fill();
    await p.submit();
    assert.equal(p.ids.termsYes.disabled, false);
  });

  test("I do not agree, and the browser's Back: nothing sent, the form empty, passwords too, and one line why", async () => {
    for (const how of ["refuse", "back"]) {
      const p = page();
      p.fill();
      await p.submit();
      assert.equal(p.past.entries, 2);
      p.scroll(2600);
      p[how]();
      assert.deepEqual([p.at(), p.posts().length, p.past.entries, p.ids.signupBox.hidden, p.ids.signupNote.hidden], ["form", 0, 1, false, false], how);
      assert.deepEqual(p.values, { username: "", password: "", password2: "" });
      assert.match(p.ids.signupNote.textContent, /needs your agreement to the terms of service/);
      p.fill();
      p.ids.termsRead.scrollTop = 0;
      await p.submit();
      assert.deepEqual([p.ids.termsYes.disabled, p.ids.signupNote.hidden], [true, true]); // from the beginning: read again
    }
  });

  test("the service says no: back at the form with what was typed; the next try asks again", async () => {
    const p = page({ answer: { status: 409, data: { error: "username_taken", message: "That username is taken." } } });
    p.fill();
    await p.submit();
    p.scroll(2600);
    await p.agree();
    assert.deepEqual([p.at(), p.ids.formError.textContent, p.values.username, p.values.password, p.past.entries], ["form", "That username is taken.", "Trinity", PW, 1]);
    await p.submit();
    assert.deepEqual([p.at(), p.ids.termsYes.disabled, p.posts().length], ["terms", false, 1]);
  });

  test("the text does not come: said at the form, nothing agreed to; an old copy of the page: the service's message", async () => {
    const p = page();
    p.terms = false;
    p.fill();
    await p.submit();
    assert.deepEqual([p.at(), p.posts().length], ["form", 0]);
    assert.match(p.ids.formError.textContent, /could not be loaded/);
    const old = page({ step: false, answer: { status: 400, data: { error: "terms_required", message: "load it again" } } });
    old.fill();
    await old.submit();
    assert.deepEqual([old.posts()[0].body.terms, old.ids.formError.textContent], [null, "load it again"]);
  });
});
