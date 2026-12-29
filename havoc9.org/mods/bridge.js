// HAVOC9: how the mods page talks to the game that shows it in its Browse Content window (docs/MODS_BRIDGE.txt, sections 2 and 3). The page
// only names a mod and a release; the game asks the player, fetches, checks and installs. In a normal browser there is no game and nothing
// here does anything.
//
// window.h9mods.start(changed)  resolves to true when a game answered; changed() runs at every new state
//              .game            its version, "1.75" or "1.75b", or null
//              .of(id)          { version, on, state, percent, text } for a mod it has, or null
//              .send(what, id, version)
//              .again(id)       asks once more for the release that did not come; .again(id, true) only says whether it can
//              .patient(url, options)  fetch, for what only reads: tried three times
//              .agreed(version) tells the game which version of the terms its account has said yes to: { h9mods: 1, do: "terms", version: 1 }
// window.h9ingame    true in the game's window, from the start
(() => {
  "use strict";

  const port = window.chrome && window.chrome.webview && window.top === window ? window.chrome.webview : null;
  const mods = new Map();
  const api = { game: null, of: (id) => mods.get(id) || null, start, send, again, patient, agreed: (version) => send("terms", undefined, version) };
  window.h9mods = api;
  window.h9ingame = !!port; // known before the deferred scripts run: music.js keeps out of the game's window

  // What was asked for last, of each mod: { what, version }. Kept while the window is open, over its pages, for "Try again"; and games up to
  // 1.75e name the release they could not fetch as the version of a mod they do not have. A first install that failed is version 0, as
  // docs/MODS_BRIDGE.txt has it.
  const ASKED = "h9asked";
  function asked() { try { return JSON.parse(sessionStorage.getItem(ASKED)) || {}; } catch (e) { return {}; } }
  function note(id, last) {
    const all = asked();
    if (last) all[id] = last;
    else delete all[id];
    try { sessionStorage.setItem(ASKED, JSON.stringify(all)); } catch (e) { /* then the game's word stands */ }
  }
  function take(m) {
    const last = asked()[m.id];
    if (!last || last.version !== m.version) return m;
    if (m.state === "installed" || m.state === "restart") note(m.id, null);
    return last.what === "install" && m.state === "failed" ? { ...m, version: 0 } : m;
  }
  // the same once more, when it did not come: false when there is nothing to ask for
  function again(id, only) {
    const m = mods.get(id), last = asked()[id];
    if (!m || m.state !== "failed" || !last || last.version === m.version) return false;
    if (!only) send(last.what, id, last.version);
    return true;
  }

  // The site is asked twice more, after one second and after three, before anybody hears that it does not answer.
  async function patient(url, options) {
    for (let wait = 1000; ; wait += 2000) {
      const r = await fetch(url, options).catch((e) => { if (wait > 3000) throw e; return null; });
      if (r && (r.status < 500 || r.status === 503 || wait > 3000)) return r;
      await new Promise((done) => setTimeout(done, wait));
    }
  }

  function send(what, id, version) {
    if (!port) return;
    if (what === "install" || what === "update") note(id, { what, version });
    const m = { h9mods: 1, do: what };
    if (id !== undefined) m.id = id;
    if (version !== undefined) m.version = version;
    port.postMessage(m);
  }

  function start(changed) {
    if (!port) return Promise.resolve(false);
    return new Promise((done) => {
      setTimeout(() => done(api.game !== null), 1000);
      port.addEventListener("message", (e) => {
        const d = e.data;
        if (!d || d.h9mods !== 1 || typeof d.game !== "string" || !Array.isArray(d.mods)) return;
        const early = api.game === null;
        api.game = d.game;
        mods.clear();
        for (const m of d.mods) if (m && Number.isInteger(m.id)) mods.set(m.id, take(m));
        if (early) done(true);
        else changed();
      });
      send("hello");
    });
  }
})();
