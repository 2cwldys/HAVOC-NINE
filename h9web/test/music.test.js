// The site's music (havoc9.org/assets/music.js) with stand-ins for the browser: in a browser it shows the site's other pages in a frame
// while it plays; in the game's own window (mods/bridge.js knows it) it does nothing at all.

import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";
import { fileURLToPath } from "node:url";

const SITE = path.join(path.dirname(fileURLToPath(import.meta.url)), "..", "..", "havoc9.org");
const read = (f) => fs.readFileSync(path.join(SITE, f), "utf8");

/** The mods page as far as the two scripts ask: { win, made (the elements they made), sounds, heard, sent, go(url): whether the page change was taken over }. */
async function open({ webview, bridge = true }) {
  const made = [], sounds = [], heard = {}, asked = {}, sent = [];
  const element = (tag) => ({
    tag, style: {}, setAttribute() {}, getAttribute: () => null, append() {}, contains: () => false, addEventListener() {},
    contentWindow: { location: { href: "about:blank", replace() {} } },
  });
  const document = {
    currentScript: null, hidden: false, baseURI: "https://havoc9.org/mods/", title: "", body: element("body"), head: element("head"),
    querySelector: (s) => (s === ".nav-inner" ? element("div") : null), querySelectorAll: () => [], addEventListener() {},
    createElement: (tag) => { made.push(element(tag)); return made.at(-1); },
  };
  class Audio {
    paused = true;
    constructor() { sounds.push(this); }
    addEventListener() {}
    play() { this.paused = false; return Promise.resolve(); }
    pause() { this.paused = true; }
  }
  const box = { getItem: () => null, setItem() {} };
  const win = {
    document, Audio, URL, URLSearchParams, Event, performance, clearTimeout, clearInterval, localStorage: box, sessionStorage: box, scrollY: 0,
    setTimeout: (f, ms) => setTimeout(f, ms).unref(), setInterval: (f, ms) => setInterval(f, ms).unref(),
    location: new URL("https://havoc9.org/mods/"), history: { state: null, pushState: (s, t, u) => sent.push(u), replaceState() {} },
    addEventListener: (n, f) => (heard[n] ||= []).push(f), removeEventListener() {}, dispatchEvent() {},
    navigation: { addEventListener: (n, f) => (asked[n] ||= []).push(f) },
    chrome: webview ? { webview: { postMessage() {}, addEventListener() {} } } : {},
  };
  win.window = win.top = win.parent = win;
  vm.createContext(win);
  for (const f of [...(bridge ? ["mods/bridge.js"] : []), "assets/music.js"]) {
    document.currentScript = { src: "https://havoc9.org/" + f };
    vm.runInContext(read(f), win, { filename: f });
  }
  await new Promise((done) => setTimeout(done, 5));
  const go = (url) => {
    let taken = false;
    const e = { cancelable: true, hashChange: false, destination: { url, sameDocument: false }, downloadRequest: null, formData: null, navigationType: "push", preventDefault: () => { taken = true; } };
    for (const f of asked.navigate || []) f(e);
    return taken;
  };
  return { win, made, sounds, heard, sent, go };
}
const framed = (p) => p.made.some((e) => e.tag === "iframe");

test("in a browser: the music plays, and another page of the site is shown in the frame", async () => {
  for (const bridge of [true, false]) {
    const p = await open({ webview: false, bridge });
    assert.equal(p.sounds.length, 1);
    assert.ok(p.win.h9shell);
    assert.equal(p.go("https://example.org/"), false, "another site is left to the browser");
    assert.equal(framed(p), false);
    assert.equal(p.go("https://havoc9.org/forum/"), true);
    assert.equal(framed(p), true);
    assert.deepEqual(p.sent, ["https://havoc9.org/forum/"]);
  }
});

test("in the game's window: no music, no frame, no page change taken over", async () => {
  const p = await open({ webview: true });
  assert.equal(p.win.h9ingame, true);
  assert.equal(p.sounds.length, 0);
  assert.equal(p.win.h9shell, undefined);
  assert.deepEqual(Object.keys(p.heard), []);
  for (const url of ["https://havoc9.org/forum/", "https://havoc9.org/mods/?m=1"]) assert.equal(p.go(url), false, url);
  assert.equal(p.made.length, 0);
  assert.deepEqual(p.sent, []);
});

test("the mods page runs bridge.js before music.js, and names music.js anew, so that no older copy of it is used", () => {
  const html = read("mods/index.html");
  assert.match(html, /<script src="\.\/bridge\.js\?v=\d+"><\/script>/, "not deferred");
  assert.match(html, /<script src="\.\.\/assets\/music\.js\?v=\d+" defer><\/script>/, "deferred: after it");
  assert.doesNotMatch(html, /music\.js\?v=1253"/);
});
