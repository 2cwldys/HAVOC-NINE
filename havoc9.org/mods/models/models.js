// HAVOC9: the Models tab of the game's Browse Content (docs/GOLDMINE.txt, section 5): the gallery of goldmine/ with what installs and removes.
// All picked models are one mod to the game. A change of the picks is a new release of it, which /api/mods/goldmine makes; the game then asks
// the player and fetches only what it does not have. In a normal browser there is no game, and this is the gallery alone.
(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const game = window.h9mods, cards = new Map(), chosen = new Set();
  let inGame = false, usable = false, state = { id: 0, own: [], have: [], bytes: 0 }, have = new Set(), own = new Set(), no = new Set(), waiting = false, large = null, asked = "";

  const mb = (n) => (n >= 1073741824 ? (n / 1073741824).toFixed(1) + " GB" : Math.max(0.1, n / 1048576).toFixed(n < 10485760 ? 1 : 0) + " MB");
  const many = (n) => n.toLocaleString("en") + (n === 1 ? " model" : " models");
  const say = (text, retry) => {
    $("modelsSay").textContent = text;
    $("modelsSay").hidden = !text;
    if (!retry) return;
    const b = document.createElement("button");
    b.type = "button";
    b.className = "btn btn-ghost";
    b.textContent = "Try again";
    b.addEventListener("click", () => { say(""); retry(); });
    $("modelsSay").append(" ", b);
  };
  const mod = () => (state.id ? game.of(state.id) : null);
  const busy = () => { const m = mod(); return waiting || (!!m && m.state === "busy"); };

  async function call(method, query, body) {
    try {
      const r = await (method === "GET" ? game.patient : fetch)("/api/mods/goldmine" + query, { method, credentials: "same-origin", cache: "no-store", headers: { Accept: "application/json", ...(body ? { "Content-Type": "application/json" } : {}) }, body: body && JSON.stringify(body) });
      return { ok: r.ok, status: r.status, data: (await r.json().catch(() => null)) || {} };
    } catch (e) {
      return { ok: false, status: 0, data: {} };
    }
  }
  const trouble = (r) => r.data.message || "havoc9.org did not answer.";

  // ---- cards ----

  function paint(li, m) {
    const name = m[0], tick = li.querySelector(".models-tick"), label = li.querySelector(".models-has");
    li.classList.toggle("is-chosen", chosen.has(name));
    label.textContent = own.has(name) ? "Comes with the game" : have.has(name) ? "In your game" : "";
    label.hidden = !label.textContent;
    tick.hidden = !usable || own.has(name) || no.has(name);
    tick.setAttribute("aria-pressed", String(chosen.has(name)));
  }
  function choose(m) {
    if (!chosen.delete(m[0])) chosen.add(m[0]);
    if (cards.has(m[0])) paint(cards.get(m[0]), m);
    bar();
  }
  function repaint() {
    for (const m of window.goldExtra.list || []) if (cards.has(m[0])) paint(cards.get(m[0]), m);
    if (large) one(large);
    bar();
  }

  // ---- the bar at the foot: what is chosen, and how the game is getting on ----

  function bar() {
    const m = mod(), list = (window.goldExtra.list || []).filter((x) => chosen.has(x[0])), add = list.filter((x) => !have.has(x[0])), drop = list.filter((x) => have.has(x[0]));
    let text = "";
    if (m && m.state === "busy") text = m.percent ? "Installing: " + m.percent + "%" : "The game is asking or getting ready.";
    else if (waiting) text = "One moment.";
    else if (list.length) text = [add.length && many(add.length) + " to install, " + mb(add.reduce((n, x) => n + x[4], 0)), drop.length && many(drop.length) + " to remove"].filter(Boolean).join("; ");
    else if (asked) text = asked;
    else if (m && m.state === "failed") text = m.text;
    else if (m && m.state === "restart") text = "Done. Start the game again to use it.";
    $("modelsBarText").textContent = text;
    $("modelsBar").hidden = !text;
    document.body.classList.toggle("has-models-bar", !!text);
    const still = !busy();
    $("modelsAdd").hidden = !still || !add.length;
    $("modelsDrop").hidden = !still || !drop.length;
    $("modelsClear").hidden = !still || !list.length;
    $("modelsAgain").hidden = !still || !!list.length || !m || !game.again(state.id, true);
    $("modelsAll").disabled = !still;
    $("modelsMineText").textContent = "Only those in my game (" + have.size + ")";
    const left = (window.goldExtra.list || []).filter((x) => !have.has(x[0]) && !own.has(x[0]) && !no.has(x[0])).length;
    $("modelsAll").textContent = left || !window.goldExtra.list ? "Install all (" + mb(state.bytes) + ")" : "You have them all";
    if (!left) $("modelsAll").disabled = true;
  }

  // add: names, or "all"
  async function change(add, remove) {
    if (busy()) return;
    const m = mod(), from = m && m.version ? m.version : 0;
    asked = "";
    // none left: that is the mod itself going
    if (from && !add.length && remove.length && [...have].every((n) => remove.includes(n))) return game.send("remove", state.id);
    waiting = true;
    repaint();
    const r = await call("POST", "", { from, add, remove });
    waiting = false;
    if (r.ok) { chosen.clear(); game.send(from ? "update" : "install", r.data.id, r.data.version); }
    else asked = trouble(r);
    repaint();
  }

  // ---- one model, large ----

  function one(m) {
    large = m;
    const b = $("modelsOne"), p = $("modelsOneSay"), mine = own.has(m[0]) || no.has(m[0]);
    b.hidden = !usable || mine;
    b.disabled = busy();
    b.textContent = have.has(m[0]) ? "Remove" : "Install";
    p.hidden = !mine;
    p.textContent = own.has(m[0]) ? "The game comes with a model of this name." : "The game cannot take a model of this name.";
  }
  $("modelsOne").addEventListener("click", () => {
    const m = large;
    $("goldView").close(); // the game's question comes over the page
    if (have.has(m[0])) change([], [m[0]]);
    else change([m[0]], []);
  });

  $("modelsAdd").addEventListener("click", () => change([...chosen].filter((n) => !have.has(n)), []));
  $("modelsDrop").addEventListener("click", () => change([], [...chosen].filter((n) => have.has(n))));
  $("modelsClear").addEventListener("click", () => { chosen.clear(); repaint(); });
  $("modelsAgain").addEventListener("click", () => { asked = ""; game.again(state.id); repaint(); });
  $("modelsAll").addEventListener("click", () => change("all", []));
  $("modelsMine").addEventListener("change", () => window.goldExtra.refresh());

  window.goldExtra = {
    list: null, refresh: () => {}, ready: () => bar(), show: one,
    keep: (m) => !$("modelsMine").checked || have.has(m[0]),
    card(li, m) {
      const tick = document.createElement("button"), label = document.createElement("span");
      tick.type = "button";
      tick.className = "models-tick";
      tick.setAttribute("aria-label", "Choose " + m[0]);
      tick.addEventListener("click", () => choose(m));
      label.className = "models-has";
      li.querySelector(".gold-pic").append(label);
      li.append(tick);
      cards.set(m[0], li);
      paint(li, m);
    },
  };

  // ---- what the game has ----

  let read = -1, turn = 0;
  async function look() {
    const m = mod(), version = m && m.version ? m.version : 0;
    // while a first download runs, the number is that of the release that is not there yet
    if ((m && m.state === "busy") || version === read) return repaint();
    read = version;
    const mine = ++turn, r = await call("GET", "?from=" + version);
    if (mine !== turn) return;
    usable = r.ok;
    if (r.ok) {
      state = r.data;
      say(r.data.known ? "" : "The models in this game were picked with another account. What you install here takes their place.");
    } else {
      read = -1;
      say(r.data.error === "terms" || r.status === 403 ? "Read the terms under All mods and say yes to them; then you can install models here." : trouble(r), r.data.error === "terms" || r.status === 403 ? null : look);
    }
    have = new Set(state.have);
    own = new Set(state.own);
    no = new Set(state.no);
    $("modelsTools").hidden = !usable;
    if ($("modelsMine").checked) window.goldExtra.refresh();
    repaint();
  }

  (async () => {
    if (window.h9ingame) document.body.classList.add("in-game");
    inGame = await game.start(() => look());
    if (!inGame) return say("To install models, open Browse Content in the game's main menu and choose Models.");
    // the mod's number comes with the first answer, and then what the game has of it can be asked for
    const begin = async () => {
      const r = await call("GET", "");
      if (!r.ok && !r.data.error) return say(trouble(r), begin);
      if (r.ok) state = { ...r.data, have: [] };
      return look();
    };
    return begin();
  })();
})();
