// The site's music, on every page but the web client's: one track, over and over, quietly.
// The button beside the smoke's mutes and unmutes it: remembered in this browser (localStorage "h9music").
// It is on from the start, but browsers allow no sound before the visitor's first click or key on the site, so it is heard
// from then on. From page to page it goes on where it was (sessionStorage "h9music-t"), at once and without the slow fade in; it rests in a
// hidden tab. Nothing is downloaded while it is muted.
// While it plays, the player outlives a change of page: the page the visitor is on stays as the holder of the music and
// shows the site's other pages in a frame over all of itself, each loaded whole, with its own scripts and security rules.
// The address bar, the title, back and forward follow the frame; a reload or a shared link opens the page itself. Muted,
// or for anything that is not one of these pages, it is an ordinary page load.
// In the game's own window (Browse Content, mods/bridge.js) none of this runs: the game has its music, and it watches where that window goes.
(() => {
  if (window.h9ingame) return;
  const TRACK = new URL("yellowplanetreversed.mp3?v=1", document.currentScript.src).href, VOLUME = 0.6, FADE = 1500, BACK = 150, QUIET = 0.01; // never 0: Firefox starts a silent track without a click and stops it once it is heard
  const START = 18; // seconds: the reversed track begins with a fade out, nearly silent until here; it starts and starts over here
  const read = (box, key) => { try { return window[box].getItem(key); } catch { return null; } };
  const keep = (box, key, value) => { try { window[box].setItem(key, value); } catch { /* storage refused: it is not remembered */ } };
  const bar = document.querySelector(".nav-inner");
  if (!bar) return;
  const ROOT = new URL("../", document.currentScript.src);
  const APART = ["webclient", "play", "landing", "api"]; // always a page load of their own
  // a page of this site that can be shown in the frame
  const page = url => {
    if (url.origin !== location.origin || !url.pathname.startsWith(ROOT.pathname)) return false;
    const path = url.pathname.slice(ROOT.pathname.length), last = path.slice(path.lastIndexOf("/") + 1);
    return !APART.includes(path.split("/")[0]) && (!last.includes(".") || last.endsWith(".html"));
  };
  const file = url => url.origin === location.origin && /\.(?!html$)[^./]+$/.test(url.pathname); // a download: left to the browser
  const bare = url => url.href.split("#")[0];
  // Hands a window's links, GET forms and script-made page changes to go(url), which says whether it took them.
  function hook(win, go) {
    const doc = win.document;
    win.addEventListener("click", e => {
      if (e.defaultPrevented || e.button || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
      const a = e.target.closest?.("a[href], area[href]");
      if (!a || a.hasAttribute("download") || (a.getAttribute("target") || "_self") !== "_self") return;
      try { if (go(new URL(a.getAttribute("href"), doc.baseURI))) e.preventDefault(); } catch { /* the browser follows it */ }
    });
    win.addEventListener("submit", e => {
      const form = e.target, by = e.submitter;
      if (e.defaultPrevented || by?.hasAttribute("formaction") || by?.hasAttribute("formmethod") || form.method !== "get" || (form.target || "_self") !== "_self") return;
      try {
        const url = new URL(form.getAttribute("action") || "", doc.baseURI);
        url.search = new URLSearchParams(new win.FormData(form, by)).toString();
        if (go(url)) e.preventDefault();
      } catch { /* the browser sends it */ }
    });
    // location.href = ... and the like, where the browser tells of them
    win.navigation?.addEventListener("navigate", e => {
      if (!e.cancelable || e.hashChange || e.destination.sameDocument || e.downloadRequest != null || e.formData || e.navigationType === "reload" || e.navigationType === "traverse") return;
      try { if (go(new URL(e.destination.url))) e.preventDefault(); } catch { /* the browser goes there */ }
    });
  }
  const icon = '<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 9.5v5h3.5L12 18.5v-13L7.5 9.5H4z"/><path class="waves" d="M15.5 9a4.2 4.2 0 0 1 0 6M18.3 6.2a8.2 8.2 0 0 1 0 11.6"/><path class="slash" d="m16 9.5 5 5m0-5-5 5"/></svg>';
  const speaker = () => {
    const b = document.createElement("button");
    b.type = "button"; b.className = "smoke-toggle music-toggle"; b.setAttribute("aria-label", "Music"); b.innerHTML = icon;
    return b;
  };
  // In the frame: no player of its own. The button and the first click speak to the one that holds the music.
  let holder = null;
  try { if (window !== parent && window.frameElement?.id === "h9frame") holder = parent.h9shell; } catch { /* another site's frame */ }
  if (holder) {
    const b = speaker();
    const off = holder.watch((pressed, title) => { b.setAttribute("aria-pressed", pressed); b.title = title; });
    b.addEventListener("click", () => holder.press());
    ["pointerup", "click", "keydown"].forEach(n => addEventListener(n, e => { if (!b.contains(e.target)) holder.first(); }, true));
    addEventListener("pagehide", off);
    bar.append(b);
    hook(window, url => holder.go(url));
    window.h9framed = true;
    return;
  }
  const wanted = () => read("localStorage", "h9music") !== "off";
  const button = speaker(), watchers = new Set();
  let on = wanted(), audio = null, fade = 0, slow = !read("sessionStorage", "h9music-t");
  const playing = () => !!audio && !audio.paused;
  const show = () => {
    button.setAttribute("aria-pressed", String(on)); button.title = on ? (playing() ? "Mute the music" : "The music starts with your first click") : "Play the music";
    watchers.forEach(tell);
  };
  const tell = f => { try { f(button.getAttribute("aria-pressed"), button.title); } catch { watchers.delete(f); } };
  const save = () => { if (audio && audio.currentTime) keep("sessionStorage", "h9music-t", audio.currentTime.toFixed(2)); };
  function make() {
    audio = new Audio(); audio.preload = "auto"; audio.volume = QUIET; audio.src = TRACK;
    const from = Number(read("sessionStorage", "h9music-t")) || 0;
    audio.addEventListener("loadedmetadata", () => { audio.currentTime = from > START && from < audio.duration ? from : START; }, { once: true });
    audio.addEventListener("ended", () => { audio.currentTime = START; audio.play().catch(() => {}); });
    audio.addEventListener("play", show); audio.addEventListener("pause", () => { if (on && !document.hidden && !audio.ended) listen(true); show(); }); // stopped by the browser: the next click starts it
  }
  function rise() {
    clearInterval(fade);
    const since = performance.now(), length = slow ? FADE : BACK;
    slow = false;
    fade = setInterval(() => {
      const k = Math.min((performance.now() - since) / length, 1);
      audio.volume = Math.max(QUIET, VOLUME * k);
      if (k === 1) clearInterval(fade);
    }, 25);
  }
  function play() {
    if (!on || document.hidden || playing()) return;
    if (!audio) make();
    audio.volume = QUIET;
    audio.play().then(() => { listen(false); if (on && !document.hidden) rise(); else audio.pause(); }, () => { if (on) listen(true); show(); });
  }
  function rest() { clearInterval(fade); save(); audio?.pause(); show(); }
  // the first click or key anywhere but on the button, which has its own say
  const first = e => { if (!button.contains(e.target)) play(); };
  const listen = yes => ["pointerup", "click", "keydown"].forEach(n => (yes ? addEventListener : removeEventListener)(n, first, true));
  function turn(want, remember) {
    on = want;
    slow = remember;
    if (remember) keep("localStorage", "h9music", on ? "on" : "off");
    if (on) play(); else { listen(false); rest(); }
  }
  const press = () => turn(!on || !playing(), true);
  button.addEventListener("click", press);
  bar.append(button); show();
  document.addEventListener("visibilitychange", () => { if (document.hidden) rest(); else play(); });
  addEventListener("pagehide", rest);
  addEventListener("pageshow", e => { if (e.persisted) turn(wanted(), false); });
  addEventListener("storage", e => { if (e.key === "h9music") turn(e.newValue !== "off", false); });
  // ---- the other pages, in a frame over this one ---------------------------------------------------------------------
  let frame = null, shelved = false, driving = "", seen = "", wait = 0, entry = 0, up = null;
  const depth = [], put = history.replaceState.bind(history), add = history.pushState.bind(history);
  const inner = () => frame.contentWindow;
  const whole = url => { location.replace(url); }; // whatever goes wrong: the page itself, loaded as ever
  // brings url into the frame; the address bar is the caller's business
  function view(url, y) {
    try {
      const win = inner(), now = new URL(win.location.href);
      up = y || null;
      if (bare(now) === bare(url)) {
        if (url.hash) { driving = url.href; win.location.replace(url.href); driving = ""; seen = url.href; return; }
        if (now.hash) { win.history.replaceState(null, "", url.href); win.scrollTo({ top: y || 0, behavior: "instant" }); seen = url.href; return; }
      }
      driving = url.href;
      win.location.replace(url.href);
      clearTimeout(wait);
      wait = setTimeout(() => { if (driving === url.href) whole(url.href); }, 20000);
    } catch { whole(url.href); }
  }
  // The address bar is about to move away from this page: what it names by a relative address (the tab's icon) is pinned first.
  const pin = () => document.querySelectorAll("link[href], img[src]").forEach(e => { const k = e.tagName === "LINK" ? "href" : "src"; e.setAttribute(k, e[k]); });
  // this page is out of sight for good: nothing of it goes on working but the music
  function shelve() {
    shelved = true;
    dispatchEvent(new Event("h9:shelve"));
    const last = setTimeout(() => {}, 0), pictured = requestAnimationFrame(() => {});
    for (let i = 1; i <= last; i++) if (i !== fade && i !== wait) clearInterval(i);
    for (let i = 1; i <= pictured; i++) cancelAnimationFrame(i);
    addEventListener("visibilitychange", e => { e.stopImmediatePropagation(); if (document.hidden) rest(); else play(); }, true);
    ["resize", "scroll", "focus", "pointermove"].forEach(n => addEventListener(n, e => e.stopImmediatePropagation(), true));
    history.pushState = history.replaceState = () => {};
    document.querySelectorAll("video, audio").forEach(m => m.pause());
    document.querySelectorAll("iframe:not(#h9frame)").forEach(f => f.remove());
    const style = document.createElement("style");
    style.textContent = "body>:not(#h9frame){display:none!important}html,body{overflow:hidden!important;margin:0!important;padding:0!important}html::before,html::after,body::before,body::after{display:none!important}";
    document.head.append(style);
    setInterval(follow, 200);
  }
  // the title, the address (a page may change its own) and how far down the reader is
  function follow() {
    try {
      const win = inner();
      if (!win.h9framed || driving) return;
      const href = win.location.href;
      if (href !== seen) { seen = href; if (href !== location.href) put(history.state, "", href); }
      if (win.document.title && document.title !== win.document.title) document.title = win.document.title;
      if (up === null) depth[entry] = win.scrollY;
    } catch { /* between two pages */ }
  }
  // back to where the reader was: a page may still be filling itself
  function settle(win) {
    const y = up, since = Date.now();
    const step = () => {
      if (up !== y || inner() !== win) return;
      win.scrollTo({ top: y, behavior: "instant" });
      if (Math.abs(win.scrollY - y) > 2 && Date.now() - since < 4000) setTimeout(step, 100); else up = null;
    };
    ["wheel", "touchstart", "keydown", "mousedown"].forEach(n => win.addEventListener(n, () => { up = null; }, { once: true, passive: true }));
    step();
  }
  function loaded() {
    let win, href;
    try {
      win = inner(); href = win.location.href;
      if (href === "about:blank") return;
      if (!win.h9framed) return whole(href); // no music.js there: a closed or missing page, a file
    } catch { return whole(driving || location.href); }
    clearTimeout(wait);
    driving = "";
    if (!shelved) { shelve(); frame.style.visibility = ""; }
    seen = "";
    follow();
    if (up !== null) settle(win);
    win.focus();
  }
  function open() {
    frame = document.createElement("iframe");
    frame.id = "h9frame"; frame.title = "HAVOC 9"; frame.allow = "fullscreen; autoplay; clipboard-write; encrypted-media; picture-in-picture"; frame.allowFullscreen = true;
    frame.style.cssText = "position:fixed;inset:0;width:100%;height:100%;border:0;margin:0;z-index:2147483647;visibility:hidden";
    frame.addEventListener("load", loaded);
    document.body.append(frame);
    entry = history.state?.h9 || 0;
    put({ h9: entry }, "", location.href);
    depth[entry] = scrollY;
    addEventListener("popstate", e => {
      e.stopImmediatePropagation();
      entry = e.state?.h9 || 0;
      const url = new URL(location.href), y = depth[entry];
      driving = url.href;
      setTimeout(() => {
        try { if (inner().location.href === url.href) { driving = ""; return; } } catch { /* show() sees to it */ }
        view(url, y);
      }, 30);
    }, true);
  }
  // A link, form or script asks for url. True: taken care of here; false: the browser does what it would have done.
  function go(url) {
    if (!/^https?:$/.test(url.protocol)) return false;
    if (!frame) {
      if (!playing() || !page(url) || bare(url) === bare(new URL(location.href))) return false;
      pin();
      open();
    } else {
      if (url.href === driving) return false; // our own doing
      if (file(url)) return false;
      if (!on || !page(url)) { location.assign(url.href); return true; }
    }
    const same = url.href === location.href;
    depth.length = entry + 1;
    if (!same) entry += 1;
    (same ? put : add)({ h9: entry }, "", url.href);
    view(url);
    return true;
  }
  window.h9shell = {
    go,
    press, // the button in the frame
    first: () => { if (!playing()) play(); },
    watch: f => { watchers.add(f); tell(f); return () => watchers.delete(f); },
  };
  hook(window, url => !frame && go(url));

  play();
})();
