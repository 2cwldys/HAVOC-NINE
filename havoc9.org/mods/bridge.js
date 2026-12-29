// HAVOC9: how the mods page talks to the game that shows it in its Browse Content window (docs/MODS_BRIDGE.txt, sections 2 and 3). The page
// only names a mod and a release; the game asks the player, fetches, checks and installs. In a normal browser there is no game and nothing
// here does anything.
//
// window.h9mods.start(changed)  resolves to true when a game answered; changed() runs at every new state
//              .game            its version, "1.75", or null
//              .of(id)          { version, on, state, percent, text } for a mod it has, or null
//              .send(what, id, version)
//              .agreed(version) tells the game which version of the terms its account has said yes to: { h9mods: 1, do: "terms", version: 1 }
// window.h9ingame    true in the game's window, from the start
(() => {
  "use strict";

  const port = window.chrome && window.chrome.webview && window.top === window ? window.chrome.webview : null;
  const mods = new Map();
  const api = { game: null, of: (id) => mods.get(id) || null, start, send, agreed: (version) => send("terms", undefined, version) };
  window.h9mods = api;
  window.h9ingame = !!port; // known before the deferred scripts run: music.js keeps out of the game's window

  // Games up to 1.75b name the release they could not fetch as the version of a mod they do not have. What was asked for as a first install
  // and failed is version 0, as docs/MODS_BRIDGE.txt has it. Kept while the window is open, over its pages.
  const FIRST = "h9first";
  function firsts() { try { return JSON.parse(sessionStorage.getItem(FIRST)) || {}; } catch (e) { return {}; } }
  function first(id, version) {
    const all = firsts();
    if (version) all[id] = version;
    else delete all[id];
    try { sessionStorage.setItem(FIRST, JSON.stringify(all)); } catch (e) { /* then the game's word stands */ }
  }
  function take(m) {
    const tried = firsts()[m.id];
    if (tried && (m.state === "installed" || m.state === "restart")) first(m.id, 0);
    return tried && m.state === "failed" && m.version === tried ? { ...m, version: 0 } : m;
  }

  function send(what, id, version) {
    if (!port) return;
    if (what === "install") first(id, version);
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
        const first = api.game === null;
        api.game = d.game;
        mods.clear();
        for (const m of d.mods) if (m && Number.isInteger(m.id)) mods.set(m.id, take(m));
        if (first) done(true);
        else changed();
      });
      send("hello");
    });
  }
})();
