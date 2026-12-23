// HAVOC9: who is in game, on the site. Reads h9web's presence module (/api/presence/...) and
// draws into any element marked data-h9-presence:
//
//   data-h9-presence="now"                        who's playing: each server, its map picture,
//                                                 "<map> (<mode>)", and the players on it
//   data-h9-presence="online"                     how many are online, as a button; it opens who
//                                                 they are and where: each server with its map
//                                                 and players, the web client, the site
//   data-h9-presence="author" data-h9-user="Neo"  a forum post's author: a dot and the state
//                                                 ("PLAYING ON <server> / <map> (<mode>) / <n>
//                                                 MIN", "IN THE WEB CLIENT", "ON THE SITE", "LAST
//                                                 SEEN ..."), the badge, playtime. Every author on
//                                                 the page comes from one request
//   data-h9-presence="card" data-h9-user="Neo"    one player's full card
//   data-h9-presence="rank" data-h9-user="Neo"    one player's RANK block: the level's badge, this
//                                                 season on the H9 ladder (rating, place,
//                                                 matches, K/D), how levels are worked out.
//                                                 Nothing when they keep their numbers hidden
//   data-h9-level="Neo"                           that account's career level as a badge (Lv 0 to
//                                                 99); with data-h9-level-size="large", the
//                                                 profile's size, and with data-h9-level-elo, its
//                                                 H9 ladder MATCH rating beside it ("1.2K ELO").
//                                                 Nothing when it has none to show
//   data-h9-presence="account"                    the signed-in player's own: state, playtime,
//                                                 badge and sessions, whatever its switches say
//   data-h9-presence-settings                     the privacy switches (ACCOUNT page): in game,
//                                                 which server and map, web client, site,
//                                                 playtime, last seen; each saved on change
//   data-h9-card="Neo" on any element             a click opens Neo's card in a dialog (a click
//                                                 with Ctrl, Shift, Cmd or the middle button
//                                                 still follows a link)
//   data-h9-refresh="30"                          on a "now" or "online" element: seconds between
//                                                 redraws (default 30, at least 15)
//
// Elements added later (a forum thread drawn after its fetch) are filled as they appear. The
// server applies each player's privacy switches before anything reaches the page: what a player
// hides never arrives. A map with no picture on the site is shown as text, as the Discord card
// does. An unverified sighting (a game that did not prove the player id) is marked so.
//
// For other scripts, window.H9Presence:
//   fetchAccounts(names) -> Promise<Map(lowercase name -> view or null)>   batched, cached 15 s
//   fetchAccount(name) / fetchNow() / fetchMe()
//   renderAuthor(view) -> element or null       renderCard(view) -> element
//   renderNow(data) / renderOnline(data) / renderAccount(me) -> element
//   renderRank(rank, { name }) -> element       a view's "rank" as the RANK block
//   levelBadge(level, size) -> element or null  a career level's badge, size in CSS pixels
//   compactElo(rating) -> "1.2K"                 a rating in thousands, as beside the badge
//   fetchSettings() / renderSettings(data)      the privacy switches
//   decorate(root) -> Promise                   fills every data-h9-presence element in root
//   openCard(name) / closeCard()                the card dialog
//   playingText(playing) -> "Playing on HAVOC 9 / h9_te_neuropolis (Team Elimination) / 25 min"
//   duration(seconds) -> "3h 05m"
(() => {
  "use strict";

  const script = document.currentScript;
  const root = new URL("../", script && script.src ? script.src : location.href);
  const api = new URL("api/presence/", root);
  const DOT = " " + String.fromCharCode(183) + " ";
  const TTL = 15000;
  const BATCH = 50;
  // What "unverified" means, for its tooltips.
  const UNVERIFIED = "This game did not prove it holds the player's id (an older H9XASH, or someone using a copied id). It shows, but counts for nothing.";

  const STYLE = [
    ".h9p-dot{display:inline-block;width:.55em;height:.55em;border-radius:50%;background:var(--text-muted,#98848f);margin-right:.45em;vertical-align:middle;flex-shrink:0}",
    ".is-online>.h9p-dot,.h9p-dot.is-online{background:#be8cff;box-shadow:0 0 8px rgba(190,140,255,.55)}",
    ".h9p-dot.is-web{background:#4aa3df;box-shadow:0 0 8px rgba(74,163,223,.55)}",
    ".h9p-dot.is-site{background:var(--orange,#ff4d00);box-shadow:0 0 8px var(--orange-glow,rgba(255,77,0,.35))}",
    ".h9p-status.is-web{color:#4aa3df}.h9p-status.is-site{color:var(--orange,#ff4d00)}",
    ".h9p-settings{display:flex;flex-direction:column;gap:.9rem;max-width:640px;margin:0 auto}",
    ".h9p-switch-label{display:block}",
    ".h9p-switch-help{display:block;margin-top:.15rem;font-family:var(--font-body,sans-serif);font-size:0.95rem;letter-spacing:0;color:var(--text-dim,#c0adb8)}",
    ".h9p-settings .h9p-switch{align-items:flex-start}.h9p-settings .h9p-switch input{margin-top:.15rem;flex-shrink:0}",
    ".h9p-badge{display:inline-block;font-family:var(--font-body,sans-serif);font-size:0.88rem;color:var(--orange,#ff4d00);",
    "border:1px solid var(--border,#3a2140);padding:.05rem .4rem;white-space:nowrap}",
    ".h9p-author{display:flex;flex-direction:column;gap:.2rem;margin-top:.15rem;font-family:var(--font-body,sans-serif);font-size:0.88rem;",
    "letter-spacing:.06em;color:var(--text-dim,#c0adb8);min-width:0}",
    ".h9p-author .h9p-status{color:#be8cff;display:flex;align-items:center}",
    ".h9p-author .h9p-status.is-site{color:var(--orange,#ff4d00)}",
    ".h9p-author .h9p-where,.h9p-card .h9p-where{color:var(--text-dim,#c0adb8);overflow-wrap:anywhere}",
    ".h9p-author .h9p-line{display:flex;flex-wrap:wrap;gap:.3rem .5rem;align-items:center}",
    ".h9p-card{background:var(--bg-card,#160b1c);border:1px solid var(--border,#3a2140);color:var(--text,#f4e9e2);overflow:hidden}",
    ".h9p-card-pic{display:block;width:100%;aspect-ratio:1024/560;max-height:220px;object-fit:cover;border-bottom:1px solid var(--border,#3a2140);background:var(--bg,#0d0710)}",
    ".h9p-card-body{padding:1.1rem 1.25rem 1.25rem;display:flex;flex-direction:column;gap:.75rem}",
    ".h9p-card-head{display:flex;flex-wrap:wrap;align-items:center;gap:.5rem .75rem}",
    ".h9p-card-name{font-family:var(--font-display,sans-serif);font-size:1.15rem;color:#fff;overflow-wrap:anywhere}",
    // the forum's DEVELOPER flag: the name in the forum's developer purple wherever presence draws it
    ".h9p-card-name.is-developer,a.h9p-name.is-developer,.h9p-online a.h9p-name.is-developer,.h9p-names a.h9p-name.is-developer{color:#be8cff}",
    "a.h9p-name.is-developer:hover{color:#fff}",
    ".h9p-card .h9p-status{font-family:var(--font-body,sans-serif);font-size:0.95rem;display:flex;align-items:baseline;flex-wrap:wrap;color:var(--text,#f4e9e2)}",
    ".h9p-card .h9p-status.is-online{color:#be8cff}",
    ".h9p-author .h9p-status.is-unverified,.h9p-card .h9p-status.is-unverified,.h9p-names .is-unverified{color:var(--text-dim,#c0adb8)}",
    ".h9p-card .h9p-detail{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8)}",
    ".h9p-rows{max-width:none;margin:0}",
    ".h9p-rows .feature-row{grid-template-columns:110px 1fr;padding:.55rem .9rem;font-size:.85rem}",
    ".h9p-quiet{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8)}",
    ".h9p-links{display:flex;flex-wrap:wrap;gap:.75rem;font-family:var(--font-body,sans-serif);font-size:0.95rem;}",
    ".h9p-links a,.h9p-name{color:var(--orange,#ff4d00);text-decoration:none}",
    ".h9p-links a:hover,.h9p-name:hover{color:#fff}",
    ".h9p-now{display:flex;flex-direction:column;gap:1rem}",
    ".h9p-server{display:flex;gap:1rem;align-items:flex-start;padding:1rem;background:var(--bg-card,#160b1c);border:1px solid var(--border,#3a2140)}",
    ".h9p-thumb{width:112px;height:61px;object-fit:cover;flex-shrink:0;border:1px solid var(--border,#3a2140);background:var(--bg,#0d0710)}",
    ".h9p-server-text{display:flex;flex-direction:column;gap:.25rem;min-width:0}",
    ".h9p-server-name{font-family:var(--font-display,sans-serif);font-size:0.95rem;color:#fff}",
    ".h9p-server-game{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8);overflow-wrap:anywhere}",
    ".h9p-names{list-style:none;display:flex;flex-wrap:wrap;gap:.35rem 1rem;margin-top:.35rem;padding:0;font-family:var(--font-body,sans-serif);font-size:0.95rem}",
    ".h9p-names .h9p-more{color:var(--text-dim,#c0adb8)}",
    ".h9-level{display:inline-block;vertical-align:middle;margin:0 .3rem;flex-shrink:0}",
    ".h9-elo{display:inline-block;vertical-align:middle;margin-right:.3rem;font-family:var(--font-body,sans-serif);font-size:0.88rem;color:#be8cff;white-space:nowrap}",
    ".h9p-names li{display:flex;align-items:center}",
    ".h9p-names .h9p-for{color:var(--text-muted,#98848f);margin-left:.4rem;font-size:.78rem}",
    ".h9p-online{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8)}",
    // online now: the count, and what it opens
    ".h9p-who{position:relative;display:inline-block;max-width:100%;text-align:left;font-family:var(--font-body,sans-serif)}",
    ".h9p-who>summary{display:inline-flex;align-items:center;gap:.5rem;min-height:44px;padding:0 .9rem;cursor:pointer;list-style:none;font-size:1.05rem;font-weight:600;color:var(--text,#f4e9e2);background:rgba(22,11,28,.8);border:1px solid var(--border,#3a2140);user-select:none}",
    ".h9p-who summary::-webkit-details-marker{display:none}",
    ".h9p-who summary{list-style:none;cursor:pointer}",
    ".h9p-who>summary .h9p-dot{margin:0}",
    ".h9p-who>summary::after{content:'';width:.45rem;height:.45rem;margin:-.2rem 0 0 .2rem;border:solid currentColor;border-width:0 2px 2px 0;transform:rotate(45deg)}",
    ".h9p-who[open]>summary::after{margin-top:.25rem;transform:rotate(225deg)}",
    ".h9p-who>summary:hover,.h9p-who[open]>summary{border-color:var(--orange,#ff4d00)}",
    ".h9p-who-list{display:flex;flex-direction:column;margin-top:.5rem;padding:.3rem 1rem;max-height:min(440px,60vh);overflow:auto;overscroll-behavior:contain;background:var(--bg-card,#160b1c);border:1px solid var(--border,#3a2140)}",
    ".h9p-grp{border-top:1px solid var(--border,#3a2140)}.h9p-grp:first-child{border-top:0}",
    ".h9p-grp>summary{display:flex;align-items:center;gap:.8rem;min-height:52px;padding:.4rem 0}",
    ".h9p-grp>summary:hover .h9p-grp-name{color:var(--orange,#ff4d00)}",
    ".h9p-grp .h9p-thumb{width:62px;height:34px;object-fit:cover;flex:none}",
    ".h9p-grp-text{display:flex;flex-direction:column;flex:1;min-width:0}",
    ".h9p-grp-name{font-size:1.05rem;font-weight:600;color:#fff;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}",
    ".h9p-grp-game{font-size:.92rem;color:var(--text-dim,#c0adb8);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}",
    ".h9p-grp-count{flex:none;min-width:2ch;text-align:right;font-size:1.1rem;font-weight:700;color:#be8cff;font-variant-numeric:tabular-nums}",
    ".h9p-grp>summary::after{content:'';flex:none;width:.4rem;height:.4rem;margin:-.2rem .2rem 0 0;border:solid var(--text-dim,#c0adb8);border-width:0 2px 2px 0;transform:rotate(45deg)}",
    ".h9p-grp[open]>summary::after{margin-top:.2rem;transform:rotate(225deg)}",
    ".h9p-grp .h9p-names{margin:0;padding:0 0 .8rem}",
    ".h9p-who-more{padding:.8rem 0;border-top:1px solid var(--border,#3a2140);color:var(--text-dim,#c0adb8)}.h9p-who-more a{color:var(--text,#f4e9e2);font-weight:600}",
    ".h9p-online .h9p-count.is-site,.h9p-online .h9p-label.is-site{color:var(--orange,#ff4d00)}",
    // somebody who plays without an account: a plain name, and the mark that never leaves it
    ".h9p-guest{overflow-wrap:anywhere;min-width:0;color:var(--text-dim,#c0adb8)}",
    ".h9p-guest-tag{flex:none;margin-left:.45rem;padding:0 .35rem;border:1px solid var(--border,#3a2140);font-size:.78rem;font-weight:700;letter-spacing:.06em;color:var(--text-muted,#98848f)}",
    // the players online, by name: on the online line and in the who's-playing block
    ".h9p-online .h9p-name,.h9p-names .h9p-name{color:#fff}",
    ".h9p-online .h9p-name:hover,.h9p-names .h9p-name:hover{color:var(--orange,#ff4d00)}",
    ".h9p-account{display:flex;flex-direction:column;gap:1rem;max-width:640px;margin:0 auto}",
    ".h9p-account .h9p-card .h9p-status{font-size:.9rem}",
    // a player's RANK block: the ACCOUNT page and a forum profile
    ".h9p-rank{background:var(--bg-card,#160b1c);border:1px solid var(--border,#3a2140);color:var(--text,#f4e9e2);",
    "padding:1.1rem 1.25rem 1.25rem;display:flex;flex-direction:column;gap:.75rem}",
    ".h9p-rank:empty{display:none}",
    ".h9p-rank-head{display:flex;flex-wrap:wrap;align-items:center;gap:.75rem 1rem}",
    ".h9p-rank-head .h9-level{margin:0}",
    ".h9p-rank-title{display:flex;flex-direction:column;gap:.2rem;min-width:0}",
    ".h9p-rank-level{font-family:var(--font-display,sans-serif);font-size:1.5rem;color:#be8cff}",
    ".h9p-rank-season{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8)}",
    ".h9p-list{list-style:none;margin:0;padding:0;font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text-dim,#c0adb8)}",
    ".h9p-list li{padding:.35rem 0;border-bottom:1px solid rgba(255,77,0,.12)}",
    ".h9p-list li:last-child{border-bottom:none}",
    ".h9p-sub{font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--orange,#ff4d00)}",
    ".h9p-switch{display:flex;align-items:center;gap:.6rem;font-family:var(--font-body,sans-serif);font-size:0.95rem;color:var(--text,#f4e9e2);cursor:pointer}",
    ".h9p-switch input{width:1.1rem;height:1.1rem;accent-color:var(--orange,#ff4d00);cursor:pointer}",
    ".h9p-note{font-size:.95rem;line-height:1.5;color:var(--text-dim,#c0adb8)}",
    ".h9p-note code{background:rgba(0,0,0,.35);padding:.1em .35em;font-family:var(--font-mono,monospace);font-size:.9em;color:var(--orange,#ff4d00)}",
    ".h9p-error{min-height:1.2em;font-family:var(--font-body,sans-serif);font-size:0.95rem;color:#e0603f}",
    ".h9p-modal{position:fixed;inset:0;z-index:2000;display:flex;align-items:center;justify-content:center;padding:1rem;background:rgba(13, 7, 16,.78);backdrop-filter:blur(4px)}",
    ".h9p-modal-box{position:relative;width:min(520px,100%);max-height:calc(100vh - 2rem);overflow:auto;box-shadow:0 0 32px rgba(255,77,0,.18)}",
    ".h9p-modal-close{position:absolute;top:.5rem;right:.5rem;z-index:1;font-family:var(--font-body,sans-serif);font-size:0.88rem;",
    "padding:.35rem .6rem;background:rgba(13, 7, 16,.85);color:var(--text,#f4e9e2);border:1px solid var(--border,#3a2140);cursor:pointer}",
    ".h9p-modal-close:hover,.h9p-modal-close:focus-visible{color:var(--orange,#ff4d00);border-color:var(--orange,#ff4d00)}",
    "[data-h9-card]{cursor:pointer}",
    "@media (max-width:560px){.h9p-server{flex-direction:column}.h9p-thumb{width:100%;height:auto;aspect-ratio:1024/560}}",
  ].join("");

  let styled = false;
  function style() {
    if (styled) return;
    styled = true;
    const s = document.createElement("style");
    s.textContent = STYLE;
    document.head.appendChild(s);
  }

  // ---- small helpers ------------------------------------------------------------------------------

  function el(tag, attrs, ...children) {
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs || {})) {
      if (v === null || v === undefined || v === false) continue;
      if (k === "text") e.textContent = v;
      else if (k === "class") e.className = v;
      else e.setAttribute(k, v === true ? "" : String(v));
    }
    for (const c of children.flat()) if (c !== null && c !== undefined && c !== false) e.append(c);
    return e;
  }

  function duration(seconds) {
    const s = Math.max(0, Math.floor(Number(seconds) || 0));
    if (s < 60) return s ? "<1m" : "0m";
    const m = Math.floor(s / 60);
    if (m < 60) return m + "m";
    const h = Math.floor(m / 60);
    if (h < 48) return h + "h " + String(m % 60).padStart(2, "0") + "m";
    return Math.floor(h / 24) + "d " + (h % 24) + "h";
  }

  function since(iso) {
    const t = Date.parse(iso);
    return isFinite(t) ? Math.max(0, (Date.now() - t) / 1000) : 0;
  }

  function ago(iso) {
    const t = Date.parse(iso);
    if (!isFinite(t)) return "";
    const s = Math.max(0, (Date.now() - t) / 1000);
    if (s < 90) return "just now";
    if (s < 3600) return Math.round(s / 60) + " min ago";
    if (s < 86400 * 2) return Math.round(s / 3600) + " h ago";
    if (s < 86400 * 30) return Math.round(s / 86400) + " days ago";
    return new Date(t).toLocaleDateString(undefined, { year: "numeric", month: "short", day: "numeric" });
  }

  function day(iso) {
    const t = Date.parse(iso);
    return isFinite(t) ? new Date(t).toLocaleDateString(undefined, { year: "numeric", month: "short", day: "numeric" }) : "";
  }

  // "h9_te_neuropolis (Team Elimination)", the map and the mode as the Discord card names them
  function gameText(g) {
    if (!g) return "";
    if (g.map && g.mode) return g.map + " (" + g.mode + ")";
    return g.map || g.mode || "";
  }

  // The mode's progress, the Discord card's details line ("Siege - Insurgents attacking: 2 of 5
  // objectives"), when it says more than the mode's name.
  function progress(g) {
    return g && g.detail && g.detail !== g.mode ? g.detail : "";
  }

  // "Playing on HAVOC 9 / h9_te_neuropolis (Team Elimination) / 25 min"
  function playingText(playing) {
    if (!playing) return "";
    const parts = [playing.server ? "Playing on " + playing.server.name : "In game"];
    if (playing.server && gameText(playing)) parts.push(gameText(playing));
    if (typeof playing.minutes === "number") parts.push(playing.minutes + " min");
    return parts.join(" / ");
  }

  function profileHref(name) {
    const u = new URL("forum/user/", root);
    u.searchParams.set("u", name);
    return u.href;
  }

  function ladderHref(name) {
    const u = new URL("ladder/", root);
    u.searchParams.set("p", name);
    return u.href;
  }

  // A player's name: a link to their forum profile that opens their card; a developer's in purple.
  function nameLink(name, className, developer) {
    return el("a", { class: (className || "h9p-name") + (developer ? " is-developer" : ""), href: profileHref(name), "data-h9-card": name, text: name });
  }

  // A map picture, or nothing: one that fails to load takes itself away and leaves the text.
  function picture(url, className) {
    if (!url) return null;
    const img = el("img", { class: className, src: new URL(url, root).href, alt: "", loading: "lazy", decoding: "async" });
    img.addEventListener("error", () => img.remove(), { once: true });
    return img;
  }

  function badge(view) {
    return view && view.badge ? el("span", { class: "h9p-badge", title: "Seen in game with this account", text: "Plays in game" }) : null;
  }

  // An ELO rating in thousands, as the forum shows it beside the badge: one decimal under 10K, a
  // ".0" dropped ("1.2K", "5K"), whole thousands from 10K ("12K"). "" for no rating.
  function compactElo(n) {
    if (typeof n !== "number" || !Number.isFinite(n)) return "";
    const k = n / 1000;
    if (k >= 9.95) return Math.round(k) + "K";
    const t = Math.round(k * 10) / 10;
    return (Number.isInteger(t) ? String(t) : t.toFixed(1)) + "K";
  }

  // A career level's badge (assets/levels/, drawn by modelling/make-level-badges.mjs): Lv 0 to 99,
  // Lv 0 an account with no experience yet (shown unless the admins turn it off), size CSS pixels
  // across, from the file that size needs (24, 48 or 96 pixels, twice that for a sharp screen where
  // there is one). The picture's alt and title name the level, for a picture that does not load.
  // null when there is no level.
  const LEVELS = new URL("assets/levels/", root);
  function levelBadge(level, size = 22) {
    if (!Number.isInteger(level) || level < 0 || level > 99) return null;
    const title = "Lv " + level + ": ranked level on havoc9.org";
    const file = (px) => new URL("lv-" + level + "-" + px + ".png", LEVELS).href;
    const base = size <= 24 ? 24 : size <= 48 ? 48 : 96;
    const img = el("img", { class: "h9-level", alt: "Lv " + level, title, width: size, height: size, src: file(base), loading: "lazy", decoding: "async" });
    if (base < 96) img.setAttribute("srcset", file(base) + " 1x, " + file(base * 2) + " 2x");
    return img;
  }

  // ---- reading the API ----------------------------------------------------------------------------

  function getJson(path, opts) {
    return fetch(new URL(path, api), { credentials: "same-origin", headers: { Accept: "application/json" }, ...(opts || {}) })
      .then((r) => (r.ok ? r.json() : Promise.reject(new Error("HTTP " + r.status))));
  }

  const accounts = new Map(); // lowercase name -> { at, view } or { promise }

  // Every name's view, in as few requests as the server's cap allows; a name read in the last
  // 15 seconds is not asked again. Unknown names, and names that could not be read, are null.
  async function fetchAccounts(names) {
    const want = [];
    const keys = [];
    const seen = new Set();
    for (const raw of names || []) {
      const name = String(raw || "").trim();
      const k = name.toLowerCase();
      if (!name || name.length > 64 || seen.has(k)) continue;
      seen.add(k);
      keys.push(k);
      const c = accounts.get(k);
      if (!c || (!c.promise && Date.now() - c.at > TTL)) want.push({ name, k });
    }
    for (let i = 0; i < want.length; i += BATCH) {
      const chunk = want.slice(i, i + BATCH);
      const done = (data) => {
        const got = (data && data.accounts) || {};
        for (const x of chunk) accounts.set(x.k, { at: Date.now(), view: got[x.name] || null });
      };
      const promise = getJson("accounts?u=" + chunk.map((x) => encodeURIComponent(x.name)).join(",")).then(done, () => done(null));
      for (const x of chunk) accounts.set(x.k, { promise });
    }
    await Promise.all(keys.map((k) => accounts.get(k) && accounts.get(k).promise).filter(Boolean));
    const out = new Map();
    for (const k of keys) {
      const c = accounts.get(k);
      out.set(k, c && !c.promise ? c.view : null);
    }
    if (accounts.size > 2000) accounts.clear();
    return out;
  }

  function fetchAccount(name) {
    return getJson("account/" + encodeURIComponent(String(name || "").trim())).catch(() => null);
  }

  function fetchNow() {
    return getJson("now").catch(() => null);
  }

  function fetchMe() {
    return getJson("me", { cache: "no-store" }).catch(() => null);
  }

  // ---- drawing ------------------------------------------------------------------------------------

  // A state's words, in capitals for the small mono lines and the card's status:
  //   game     PLAYING ON <server> / <map> (<mode>) / <n> MIN   (IN GAME / <n> MIN when the
  //            player hides which server)
  //   web      IN THE WEB CLIENT
  //   site     ON THE SITE
  //   offline  LAST SEEN <time> AGO, or nothing when the player hides it
  function stateText(view) {
    if (!view) return "";
    if (view.state === "game" && view.playing) {
      const p = view.playing;
      const parts = p.server ? ["Playing on " + p.server.name] : ["In game"];
      if (p.server && gameText(p)) parts.push(gameText(p));
      if (typeof p.minutes === "number") parts.push(p.minutes + " min");
      return parts.join(" / ") + (p.verified === false ? DOT + "Unverified" : "");
    }
    if (view.state === "web") return "In the web client";
    if (view.state === "site") return "On the site";
    if (view.lastSeen) return "Last seen " + ago(view.lastSeen);
    return "";
  }

  function dot(view) {
    const cls = { game: view.playing && view.playing.verified === false ? "h9p-dot" : "h9p-dot is-online", web: "h9p-dot is-web", site: "h9p-dot is-site" }[view.state];
    return el("i", { class: cls || "h9p-dot" });
  }

  function statusClass(view) {
    if (view.state === "game") return view.playing && view.playing.verified === false ? "h9p-status is-unverified" : "h9p-status is-online";
    return "h9p-status is-" + view.state;
  }

  // A forum author's line: nothing for a player with nothing to show.
  function renderAuthor(view) {
    if (!view) return null;
    const text = stateText(view);
    const line = el("span", { class: "h9p-line" }, badge(view),
      view.playtimeSeconds > 0 ? el("span", { text: duration(view.playtimeSeconds) + " played" }) : null);
    if (!text && !line.childNodes.length) return null;
    style();
    const box = el("span", { class: "h9p-author" });
    if (text) {
      box.append(el("span", { class: statusClass(view), title: view.playing && view.playing.verified === false ? UNVERIFIED : progress(view.playing) || null },
        dot(view), text));
    }
    if (line.childNodes.length) box.append(line);
    return box;
  }

  function statusLine(view) {
    const text = stateText(view);
    // with the playtime shown, a zero means never; hidden, it says nothing either way
    if (!text) return el("div", { class: "h9p-status" }, el("i", { class: "h9p-dot" }), view.playtimeSeconds === 0 && !view.badge ? "Not seen in game yet" : "Offline");
    return el("div", { class: statusClass(view), title: view.playing && view.playing.verified === false ? UNVERIFIED : null }, dot(view), text);
  }

  function rows(list) {
    return el("div", { class: "feature-list h9p-rows" }, list.filter(Boolean).map(([k, v]) =>
      el("div", { class: "feature-row" }, el("span", { class: "feature-label", text: k }), el("span", { class: "feature-value", text: v }))));
  }

  // One player's full card (the dialog, a profile page).
  function renderCard(view, { name } = {}) {
    style();
    const card = el("div", { class: "h9p-card" });
    const username = (view && view.username) || name || "";
    if (view && view.state === "game" && view.playing) card.append(picture(view.playing.mapPicture, "h9p-card-pic") || "");
    const body = el("div", { class: "h9p-card-body" });
    card.append(body);
    body.append(el("div", { class: "h9p-card-head" }, el("span", { class: "h9p-card-name" + (view && view.developer ? " is-developer" : ""), text: username }),
      levelBadge(view ? view.level : null, 40), badge(view)));
    if (!view) {
      body.append(el("p", { class: "h9p-quiet", text: "No such player, or the site could not be reached." }));
      return card;
    }
    body.append(statusLine(view));
    const detail = view.state === "game" ? progress(view.playing) : "";
    if (detail) body.append(el("div", { class: "h9p-detail", text: detail }));
    const top = Array.isArray(view.servers) && view.servers.length ? view.servers[0] : null;
    const facts = [
      view.playtimeSeconds !== null && view.playtimeSeconds !== undefined ? ["Playtime", duration(view.playtimeSeconds)] : null,
      view.firstSeen ? ["First seen", day(view.firstSeen)] : null,
      top ? ["Most played", top.server.name + DOT + duration(top.seconds)] : null,
    ];
    if (facts.some(Boolean)) body.append(rows(facts));
    body.append(el("div", { class: "h9p-links" }, el("a", { href: profileHref(username), text: "Forum profile" })));
    return card;
  }

  // A player's RANK block (the ACCOUNT page, a forum profile), from a view's "rank" (compete.js,
  // rankOf): the career level's badge and its experience, the H9 ladder's rating as the ELO figure
  // ("1.2K ELO"), this season, its rating and place there, the season's matches, wins and losses,
  // kills, deaths (and assists, where a server counted them) and K/D, and the H9 ladder's STRATEGY
  // rating, place and record once the player has one (rank.strategy). An empty box, which the page
  // hides, when rank is null.
  function renderRank(rank, { name } = {}) {
    style();
    const box = el("div", { class: "h9p-rank" });
    if (!rank) return box;
    const level = Number.isInteger(rank.level) ? rank.level : null;
    const season = rank.season ? "Season " + rank.season.number + (rank.season.started ? ", since " + day(rank.season.started) : "") : "";
    box.append(el("span", { class: "h9p-sub", text: "Rank" }),
      el("div", { class: "h9p-rank-head" }, levelBadge(level, 72),
        el("div", { class: "h9p-rank-title" },
          level !== null ? el("span", { class: "h9p-rank-level", text: "LV " + level }) : null,
          rank.h9 ? el("span", { class: "h9-elo", title: "H9 ladder rating " + rank.h9.elo, text: compactElo(rank.h9.elo) + " ELO" }) : null,
          season ? el("span", { class: "h9p-rank-season", text: season }) : null)));
    const h9 = rank.h9 || null;
    const played = !!h9 && h9.matches > 0;
    box.append(rows([
      h9 ? ["H9 ladder", h9.elo + DOT + "#" + h9.place] : null,
      ["Matches", played ? h9.matches + DOT + h9.wins + " won" + DOT + h9.losses + " lost" : "None yet"],
      h9 && (h9.kills || h9.deaths || h9.assists) ? (Number.isInteger(h9.assists)
        ? ["K / D / A", h9.kills + " / " + h9.deaths + " / " + h9.assists + DOT + "K/D " + Number(h9.kd).toFixed(2)]
        : ["K / D", h9.kills + " / " + h9.deaths + DOT + Number(h9.kd).toFixed(2)]) : null,
      rank.strategy ? ["Strategy", rank.strategy.elo + DOT + "#" + rank.strategy.place + DOT + rank.strategy.wins + " won" + DOT + rank.strategy.losses + " lost"] : null,
      ["Career XP", String(rank.xp || 0)],
    ]));
    if (!played) box.append(el("p", { class: "h9p-quiet", text: "No ranked matches yet this season." }));
    if (name) box.append(el("div", { class: "h9p-links" }, el("a", { href: ladderHref(name), text: "On the ladder" })));
    return box;
  }

  // A list of names shows at most NAMES_SHOWN of them, then "and N others".
  const NAMES_SHOWN = 12;

  function capped(list, draw) {
    const out = list.slice(0, NAMES_SHOWN).map(draw);
    if (list.length > NAMES_SHOWN) out.push(el("li", { class: "h9p-more", text: "and " + (list.length - NAMES_SHOWN) + " others" }));
    return out;
  }

  // names joined by commas into line, the first NAMES_SHOWN, then "and N others"
  function namesInto(line, list) {
    list.slice(0, NAMES_SHOWN).forEach((p, i) => {
      if (i) line.append(", ");
      line.append(nameLink(p.username, null, p.developer));
    });
    if (list.length > NAMES_SHOWN) line.append(" and " + (list.length - NAMES_SHOWN) + " others");
  }

  // The people on a server who play without an account: their names, as the server gives them, each
  // with the GUEST mark, no link and no card; unnamed ones (an older server gives a number alone, and a
  // long list is cut) in one line. null when there are none.
  const GUEST = "Plays without a havoc9.org account. The name is not checked: it may be anybody's.";
  const guestCount = (s) => Math.max(Number(s.guestCount) || 0, Array.isArray(s.guests) ? s.guests.length : 0);
  const onServer = (s) => s.players.length + guestCount(s);

  function guestItem(g) {
    return el("li", { title: GUEST }, el("i", { class: "h9p-dot is-online" }), el("bdi", { class: "h9p-guest", text: g.name || "no name" }),
      el("span", { class: "h9p-guest-tag", text: "GUEST" }), el("span", { class: "h9p-for", text: typeof g.minutes === "number" ? g.minutes + " min" : "" }));
  }

  function guestItems(s, room) {
    const named = (s.guests || []).slice(0, Math.max(0, room)), rest = guestCount(s) - named.length;
    const out = named.map(guestItem);
    if (rest > 0) out.push(el("li", { class: "h9p-more", title: GUEST, text: named.length ? "and " + rest + (rest === 1 ? " other guest" : " other guests") : rest + (rest === 1 ? " guest" : " guests") + ", playing without an account" }));
    return out;
  }

  // "3 playing, 1 guest": everybody on the server, and how many of them are guests; "" without guests
  function playingCount(s) {
    const n = guestCount(s);
    return n ? onServer(s) + " playing, " + n + (n === 1 ? " guest" : " guests") : "";
  }

  // Who's playing: each server with its picture, "<map> (<mode>)" and its players; then the
  // players in game somewhere they keep to themselves, and who is in the web client or on the site.
  function renderNow(data) {
    style();
    const box = el("div", { class: "h9p-now" });
    const servers = data && Array.isArray(data.servers) ? data.servers : [];
    const elsewhere = (data && data.elsewhere) || [];
    if (!servers.length && !elsewhere.length) {
      box.append(el("p", { class: "h9p-quiet", text: data ? "Nobody with a havoc9.org account is in game right now." : "Who's online could not be read just now." }));
    }
    const who = (p) => el("li", p.verified === false ? { class: "is-unverified", title: UNVERIFIED } : null,
      el("i", { class: p.verified === false ? "h9p-dot" : "h9p-dot is-online" }), nameLink(p.username, null, p.developer),
      el("span", { class: "h9p-for", text: p.verified === false ? "unverified" : typeof p.minutes === "number" ? p.minutes + " min" : "" }));
    for (const s of servers) {
      box.append(el("div", { class: "h9p-server" }, picture(s.mapPicture, "h9p-thumb"),
        el("div", { class: "h9p-server-text" },
          el("span", { class: "h9p-server-name", text: s.server.name }),
          gameText(s) ? el("span", { class: "h9p-server-game", text: gameText(s) }) : null,
          progress(s) ? el("span", { class: "h9p-server-game", text: progress(s) }) : null,
          playingCount(s) ? el("span", { class: "h9p-server-game", text: playingCount(s) }) : null,
          el("ul", { class: "h9p-names" }, capped(s.players, who), guestItems(s, NAMES_SHOWN - s.players.length)))));
    }
    if (elsewhere.length) {
      box.append(el("div", { class: "h9p-server" }, el("div", { class: "h9p-server-text" },
        el("span", { class: "h9p-server-name", text: "In game" }),
        el("span", { class: "h9p-server-game", text: "on a server they keep to themselves" }),
        el("ul", { class: "h9p-names" }, capped(elsewhere, who)))));
    }
    for (const [list, label, cls] of [[data && data.web, "In the web client", "is-web"], [data && data.site, "On the site", "is-site"]]) {
      if (!list || !list.length) continue;
      const line = el("div", { class: "h9p-online" }, el("i", { class: "h9p-dot " + cls }), el("span", { class: "h9p-label " + cls, text: label }), ": ");
      namesInto(line, list);
      box.append(line);
    }
    return box;
  }

  // One player in a list: the dot, the name, and the minutes on the server.
  function whoItem(p, cls) {
    return el("li", p.verified === false ? { class: "is-unverified", title: UNVERIFIED } : null,
      el("i", { class: p.verified === false ? "h9p-dot" : "h9p-dot " + cls }), nameLink(p.username, null, p.developer),
      cls === "is-online" ? el("span", { class: "h9p-for", text: p.verified === false ? "unverified" : typeof p.minutes === "number" ? p.minutes + " min" : "" }) : null);
  }

  // Who the count stands for and where they are, however many: a row with its own count for each
  // server (the SERVERS_SHOWN fullest; the servers page has them all), for those who keep theirs to
  // themselves, for the web client and for the site. A row opens its names, NAMES_OPEN at most.
  // With few people about every row is open from the start; a row somebody opened or closed stays so.
  const SERVERS_SHOWN = 6, NAMES_OPEN = 30, FEW = 12, LIST_LIMIT = 200; // LIST_LIMIT: what h9web sends of one list at most
  const amount = (list) => list.length + (list.length >= LIST_LIMIT ? "+" : "");

  function whoRow(key, name, game, map, count, list, cls, open, server) {
    const names = el("ul", { class: "h9p-names" }, list.slice(0, NAMES_OPEN).map((p) => whoItem(p, cls)));
    if (list.length > NAMES_OPEN) names.append(el("li", { class: "h9p-more", text: "and " + (list.length - NAMES_OPEN) + (list.length >= LIST_LIMIT ? " or more" : "") + " others" }));
    if (server) names.append(...guestItems(server, NAMES_OPEN - list.length));
    const people = server ? playingCount(server) : "";
    return el("details", { class: "h9p-grp", "data-h9-row": key, open },
      el("summary", null, map ? picture(map, "h9p-thumb") : el("i", { class: "h9p-dot " + cls }),
        el("span", { class: "h9p-grp-text" }, el("span", { class: "h9p-grp-name", text: name }), game ? el("span", { class: "h9p-grp-game", text: game }) : null,
          people ? el("span", { class: "h9p-grp-game", text: people }) : null),
        el("span", { class: "h9p-grp-count", text: count })), names);
  }

  function whoList(data, people, chosen) {
    const servers = data.servers || [], out = [];
    const isOpen = (key) => chosen.has(key) ? chosen.get(key) : people <= FEW;
    for (const s of servers.slice(0, SERVERS_SHOWN)) {
      const key = "server " + s.server.address;
      out.push(whoRow(key, s.server.name, [gameText(s), progress(s)].filter(Boolean).join(DOT), s.mapPicture, guestCount(s) ? String(onServer(s)) : amount(s.players), s.players, "is-online", isOpen(key), s));
    }
    if (servers.length > SERVERS_SHOWN) {
      const rest = servers.slice(SERVERS_SHOWN), n = rest.reduce((sum, s) => sum + onServer(s), 0);
      const here = /\/servers\/?(index\.html)?$/.test(location.pathname);
      out.push(el("div", { class: "h9p-who-more" }, n + " more on " + rest.length + (rest.length === 1 ? " other server" : " other servers") + (here ? ", all in the list above." : ". "),
        here ? null : el("a", { href: new URL("servers/", root).href, text: "See every server" })));
    }
    for (const [key, list, label, cls] of [["elsewhere", data.elsewhere, "In game, server not shown", "is-online"], ["web", data.web, "In the web client", "is-web"], ["site", data.site, "On the site", "is-site"]]) {
      if (list && list.length) out.push(whoRow(key, label, null, null, amount(list), list, cls, isOpen(key)));
    }
    return out;
  }

  // Online now: only how many, as a button that opens who and where. Given the element drawn
  // before, it is brought up to date in place, so it stays open and keeps the keyboard.
  function renderOnline(data, before) {
    style();
    if (!data) return before || el("div", { class: "h9p-online-box" });
    // data.players counts everyone in game, also past what the lists hold
    const web = (data.web || []).length, site = (data.site || []).length, listed = (data.servers || []).reduce((n, s) => n + s.players.length, (data.elsewhere || []).length);
    const guests = (data.servers || []).reduce((n, s) => n + guestCount(s), 0);
    const playing = Math.max(Number(data.players) || 0, listed) + Math.max(Number(data.guests) || 0, guests), count = playing + web + site, more = web >= LIST_LIMIT || site >= LIST_LIMIT;
    if (!count) return el("div", { class: "h9p-online" }, el("i", { class: "h9p-dot" }), "Nobody online right now");
    const box = before && before.matches("details.h9p-who") ? before
      : el("details", { class: "h9p-who" }, el("summary"), el("div", { class: "h9p-who-list" }));
    box.firstChild.replaceChildren(el("i", { class: "h9p-dot " + (playing ? "is-online" : web ? "is-web" : "is-site") }), count.toLocaleString("en-US") + (more ? "+" : "") + " online");
    // drawn anew in place: the scroll, the keyboard's place and the rows somebody opened or closed stay
    const list = box.lastChild, top = list.scrollTop, chosen = box.h9rows || (box.h9rows = new Map());
    const at = list.contains(document.activeElement) ? document.activeElement : null, row = at && at.closest("[data-h9-row]");
    const place = at && { row: row && row.getAttribute("data-h9-row"), card: at.getAttribute("data-h9-card") };
    list.replaceChildren(...whoList(data, count, chosen));
    for (const d of list.querySelectorAll("details")) d.firstChild.addEventListener("click", () => chosen.set(d.getAttribute("data-h9-row"), !d.open));
    list.scrollTop = top;
    if (place) {
      const d = [...list.querySelectorAll("[data-h9-row]")].find((n) => n.getAttribute("data-h9-row") === place.row);
      const a = d && (place.card ? [...d.querySelectorAll("[data-h9-card]")].find((n) => n.getAttribute("data-h9-card") === place.card) : d.firstChild);
      if (a) a.focus({ preventScroll: true });
    }
    return box;
  }

  function drawOnline(node, data) {
    const before = node.firstElementChild, now = renderOnline(data, before);
    if (now !== before) node.replaceChildren(now);
  }

  // a click beside the open list, or Escape, closes it (not while a player's card lies over the page)
  document.addEventListener("click", (e) => {
    for (const d of document.querySelectorAll("details.h9p-who[open]")) if (e.target.isConnected && !d.contains(e.target) && !e.target.closest(".h9p-modal")) d.open = false;
  });
  document.addEventListener("keydown", (e) => {
    if (e.key !== "Escape" || document.querySelector(".h9p-modal")) return;
    for (const d of document.querySelectorAll("details.h9p-who[open]")) { d.open = false; d.firstChild.focus(); }
  });

  // The signed-in player's own presence: everything, whatever the privacy switches say.
  function renderAccount(me) {
    style();
    const box = el("div", { class: "h9p-account" });
    if (!me) return box;
    const online = me.online || [];
    // the place that counts first, then held ones, then unverified ones
    const order = { counted: 0, held: 1, unverified: 2 };
    online.sort((a, b) => (order[a.state] ?? 3) - (order[b.state] ?? 3));
    const view = { username: me.username, level: me.level, state: me.state, badge: me.badge, playing: online[0] || null,
      playtimeSeconds: me.playtimeSeconds, lastSeen: me.lastSeen, firstSeen: me.firstSeen, servers: me.servers || [] };
    const card = renderCard(view);
    box.append(card);
    const body = card.querySelector(".h9p-card-body");
    for (const p of online) {
      const bits = [p === view.playing ? "" : stateText({ state: "game", playing: p })];
      if (p.name) bits.push("as " + p.name);
      if (p.via === "web") bits.push("in the browser");
      if (p.via === "game") bits.push("in the game");
      if (!p.listed) bits.push("on an unlisted server, which never shows to anyone else");
      if (p.state === "held") bits.push("not counted: you are counted on another server at the same time (an admin sees this)");
      if (p.state === "unverified") bits.push("not counted: this game did not prove your player id; it needs an H9XASH that answers the server's check");
      const text = bits.filter(Boolean).join(DOT);
      if (text) body.append(el("div", { class: "h9p-detail", text }));
    }
    if ((me.sessions || []).length) {
      body.append(el("span", { class: "h9p-sub", text: "Latest sessions" }));
      body.append(el("ul", { class: "h9p-list" }, me.sessions.slice(0, 5).map((x) =>
        el("li", { text: x.server.name + DOT + duration(x.seconds) + DOT + ago(x.ended) + (x.name ? DOT + "as " + x.name : "") + (x.via === "web" ? DOT + "in the browser" : "") }))));
    }
    if (!me.badge) {
      body.append(el("p", { class: "h9p-note" },
        "A server knows you by your player id. In the browser that happens by itself. In the downloaded game, run ",
        el("code", { text: "enter_userid.cmd" }), " in the H9XASH folder and paste your player id (COPY on the PLAYER ID line at the top of this page); your next game is then counted here."));
    }
    if (me.rank) box.append(renderRank(me.rank, { name: me.username }));
    return box;
  }

  // The privacy switches, for the ACCOUNT page: each saved as soon as it is changed.
  const SWITCHES = [
    ["game", "Show that I'm in game", "Others see when you are in game on an H9 server."],
    ["where", "Show which server and map", "With the above: which server, map and mode, with the map's picture."],
    ["web", "Show when I'm in the web client", "Others see when the web client is open and you are in its menu."],
    ["site", "Show when I'm on the site", "Others see when you used havoc9.org in the last few minutes, signed in."],
    ["playtime", "Show my playtime", "Your playtime and the PLAYS IN GAME badge."],
    ["lastSeen", "SHOW \"LAST SEEN\"", "When you are none of the above: when you were last seen, in what you show."],
  ];

  function renderSettings(data) {
    style();
    const box = el("div", { class: "h9p-settings" });
    if (!data || !data.privacy) {
      box.append(el("p", { class: "h9p-quiet", text: data === null ? "Sign in to choose what others see of you." : "Your settings could not be read just now." }));
      return box;
    }
    const error = el("p", { class: "h9p-error", role: "alert" });
    for (const [key, label, help] of SWITCHES) {
      const input = el("input", { type: "checkbox" });
      input.checked = !!data.privacy[key];
      input.addEventListener("change", async () => {
        const want = input.checked;
        input.disabled = true;
        error.textContent = "";
        try {
          const r = await fetch(new URL("settings", api), {
            method: "POST", credentials: "same-origin", cache: "no-store",
            headers: { "Content-Type": "application/json", Accept: "application/json" },
            body: JSON.stringify({ [key]: want }),
          });
          const d = await r.json().catch(() => ({}));
          if (!r.ok) throw new Error(d.message || "Could not save that. Try again.");
          accounts.clear();
        } catch (e) {
          input.checked = !want;
          error.textContent = e.message || "Could not save that. Try again.";
        } finally {
          input.disabled = false;
        }
      });
      box.append(el("label", { class: "h9p-switch" }, input, el("span", null, el("span", { class: "h9p-switch-label", text: label }),
        el("span", { class: "h9p-switch-help", text: help }))));
    }
    const defaults = data.defaults || {};
    const off = SWITCHES.filter(([k]) => defaults[k] === false).map(([, label]) => label.toLowerCase());
    box.append(el("p", { class: "h9p-note", text: "You always see all of yours. New accounts start with " +
      (off.length ? "everything on but " + off.join(", ") : "everything on") + ". A change shows within a few seconds." }));
    box.append(error);
    return box;
  }

  function fetchSettings() {
    return fetch(new URL("settings", api), { credentials: "same-origin", cache: "no-store", headers: { Accept: "application/json" } })
      .then((r) => (r.status === 401 ? null : r.ok ? r.json() : undefined))
      .catch(() => undefined);
  }

  // ---- the card dialog ----------------------------------------------------------------------------

  let modal = null;
  let opener = null;

  function closeCard() {
    if (!modal) return;
    modal.remove();
    modal = null;
    document.removeEventListener("keydown", onKey, true);
    if (opener && typeof opener.focus === "function") opener.focus();
    opener = null;
  }

  function onKey(e) {
    if (e.key === "Escape") {
      e.preventDefault();
      closeCard();
    } else if (e.key === "Tab" && modal) {
      const focusable = modal.querySelectorAll("a[href],button");
      if (!focusable.length) return;
      const first = focusable[0];
      const last = focusable[focusable.length - 1];
      if (e.shiftKey && document.activeElement === first) {
        e.preventDefault();
        last.focus();
      } else if (!e.shiftKey && document.activeElement === last) {
        e.preventDefault();
        first.focus();
      }
    }
  }

  async function openCard(name) {
    name = String(name || "").trim();
    if (!name) return;
    style();
    closeCard();
    opener = document.activeElement;
    const content = el("div", null, el("div", { class: "h9p-card" }, el("div", { class: "h9p-card-body" }, el("span", { class: "h9p-quiet", text: "Loading " + name + "..." }))));
    const close = el("button", { type: "button", class: "h9p-modal-close", text: "Close" });
    close.addEventListener("click", closeCard);
    const box = el("div", { class: "h9p-modal-box" }, close, content);
    modal = el("div", { class: "h9p-modal", role: "dialog", "aria-modal": "true", "aria-label": name + "'s player card" }, box);
    modal.addEventListener("click", (e) => { if (e.target === modal) closeCard(); });
    document.addEventListener("keydown", onKey, true);
    document.body.appendChild(modal);
    close.focus();
    const mine = modal;
    const view = await fetchAccount(name);
    if (modal !== mine) return;
    content.replaceChildren(renderCard(view, { name }));
  }

  document.addEventListener("click", (e) => {
    const target = e.target instanceof Element ? e.target.closest("[data-h9-card]") : null;
    if (!target || e.defaultPrevented || e.button !== 0 || e.ctrlKey || e.metaKey || e.shiftKey || e.altKey) return;
    e.preventDefault();
    openCard(target.getAttribute("data-h9-card"));
  });

  document.addEventListener("keydown", (e) => {
    if (e.key !== "Enter" && e.key !== " ") return;
    const target = e.target instanceof Element ? e.target.closest("[data-h9-card]") : null;
    if (!target || target.tagName === "A" || target.tagName === "BUTTON") return;
    e.preventDefault();
    openCard(target.getAttribute("data-h9-card"));
  });

  // ---- filling the page ---------------------------------------------------------------------------

  const timers = new WeakMap();

  function refreshEvery(node, draw) {
    if (timers.has(node)) return;
    const seconds = Math.max(15, Number(node.getAttribute("data-h9-refresh")) || 30);
    const timer = setInterval(() => {
      if (!node.isConnected) {
        clearInterval(timer);
        timers.delete(node);
        return;
      }
      if (document.visibilityState === "visible") draw();
    }, seconds * 1000);
    timers.set(node, timer);
  }

  async function decorate(scope) {
    const base = scope && scope.querySelectorAll ? scope : document;
    const found = [...base.querySelectorAll("[data-h9-presence]")];
    if (base !== document && base.matches && base.matches("[data-h9-presence]")) found.unshift(base);
    const settings = [...base.querySelectorAll("[data-h9-presence-settings]")];
    if (base !== document && base.matches && base.matches("[data-h9-presence-settings]")) settings.unshift(base);
    const levels = [...base.querySelectorAll("[data-h9-level]")];
    if (base !== document && base.matches && base.matches("[data-h9-level]")) levels.unshift(base);
    if (!found.length && !settings.length && !levels.length) return;
    const of = (kind) => found.filter((n) => n.getAttribute("data-h9-presence") === kind);
    const work = [];

    const user = (n) => String(n.getAttribute("data-h9-user") || "").trim();
    // every [data-h9-level] at once, through the same batched, cached read the authors use
    const levelName = (n) => String(n.getAttribute("data-h9-level") || "").trim();
    const named = levels.filter(levelName);
    if (named.length) {
      style();
      work.push(fetchAccounts(named.map(levelName)).then((views) => {
        for (const n of named) {
          const v = views.get(levelName(n).toLowerCase());
          const node = v ? levelBadge(v.level, n.getAttribute("data-h9-level-size") === "large" ? 72 : 22) : null;
          const elo = v && n.hasAttribute("data-h9-level-elo") && typeof v.elo === "number"
            ? el("span", { class: "h9-elo", title: "H9 ladder rating " + v.elo, text: compactElo(v.elo) + " ELO" }) : null;
          n.replaceChildren(...[node, elo].filter(Boolean));
        }
      }));
    }
    const authors = of("author").filter(user);
    if (authors.length) {
      work.push(fetchAccounts(authors.map(user)).then((views) => {
        for (const n of authors) {
          const node = renderAuthor(views.get(user(n).toLowerCase()));
          n.replaceChildren(...(node ? [node] : []));
        }
      }));
    }
    // a profile's card and its RANK block: one read of the card for each name
    const reads = new Map();
    const read = (name) => {
      const k = name.toLowerCase();
      if (!reads.has(k)) reads.set(k, fetchAccount(name));
      return reads.get(k);
    };
    for (const n of of("card").filter(user)) {
      work.push(read(user(n)).then((v) => n.replaceChildren(renderCard(v, { name: user(n) }))));
    }
    for (const n of of("rank").filter(user)) {
      work.push(read(user(n)).then((v) => {
        const box = v && v.rank ? renderRank(v.rank, { name: v.username }) : null;
        n.replaceChildren(...(box ? [box] : []));
      }));
    }

    const live = of("now").concat(of("online"));
    if (live.length) {
      const draw = () => fetchNow().then((data) => {
        for (const n of of("now")) if (data || !n.childNodes.length) n.replaceChildren(renderNow(data));
        for (const n of of("online")) if (data || !n.childNodes.length) drawOnline(n, data);
      });
      work.push(draw());
      for (const n of live) refreshEvery(n, () => fetchNow().then((data) => {
        if (!data) return;
        if (n.getAttribute("data-h9-presence") === "now") n.replaceChildren(renderNow(data));
        else drawOnline(n, data);
      }));
    }

    if (of("account").length) {
      work.push(fetchMe().then((me) => {
        for (const n of of("account")) n.replaceChildren(renderAccount(me));
      }));
    }
    if (settings.length) {
      work.push(fetchSettings().then((data) => {
        for (const n of settings) n.replaceChildren(renderSettings(data));
      }));
    }
    await Promise.all(work);
  }

  // Elements drawn later by other scripts are filled once they are in the page.
  const HOOKS = "[data-h9-presence],[data-h9-presence-settings],[data-h9-level]";
  let queued = [];
  let pending = false;
  const observer = new MutationObserver((records) => {
    for (const r of records) {
      for (const node of r.addedNodes) {
        if (!(node instanceof Element)) continue;
        if (node.matches(HOOKS) || node.querySelector(HOOKS)) queued.push(node);
      }
    }
    if (!queued.length || pending) return;
    pending = true;
    setTimeout(() => {
      const nodes = queued.filter((n) => n.isConnected && !queued.some((m) => m !== n && m.contains(n)));
      queued = [];
      pending = false;
      for (const n of nodes) decorate(n);
    }, 30);
  });

  function startPage() {
    decorate(document);
    observer.observe(document.body, { childList: true, subtree: true });
  }

  window.H9Presence = {
    fetchAccounts, fetchAccount, fetchNow, fetchMe,
    fetchSettings, renderSettings,
    renderAuthor, renderCard, renderNow, renderOnline, renderAccount, renderRank, levelBadge, compactElo,
    decorate, openCard, closeCard, playingText, duration,
  };

  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", startPage, { once: true });
  else startPage();
})();
