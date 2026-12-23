// HAVOC 9 web client: runs H9XASH (Xash3D FWGS built for WebAssembly) and the game in this page.
//
// settings.json, beside this file, says where the build is and how the game reaches servers:
//   engine     folder with xash.js and xash.wasm, the engine build
//   game       folder the game files are served from: the root of the engine's disk
//   manifest   every game file with its size and hash (tools\make_webclient_game.py)
//   preload    the files fetched before the engine starts; optional
//   gamedir    the game's folder on that disk
//   args       more engine command line arguments
//   commands   console commands run once the engine is up
//   fonts      browser fonts for VGUI text: [{ family, file, weight, style }], file as the manifest
//              names it; in place of the manifest's own list, which the packer makes from fonts.txt
//   relay      the relay's path on this site, or a wss:// URL: one relay for every H9 server
//   master     the address the relay answers as the master server, which the game's server browser
//              asks for H9's servers
//   servers    [{ name, address: "ip:port" }]: small JOIN links under PLAY, shortcuts to a server
//
// PLAY starts the game to its main menu, as starting H9XASH does: the player finds a server in the
// menu's server browser and joins it there, and can leave it and join another without reloading
// the page. Until engine/xash.js and the manifest can both be fetched, the page keeps its own text,
// which says the client is in preparation; it looks again every 10 seconds for two minutes, so a
// site restart or a new build being put in place does not leave it there.
//
// A page has no UDP. Each engine socket is one WebSocket to the relay, and each message on it is
// one datagram: 4 bytes of IPv4 address and 2 of port, both in network order, then the payload.
// The address is the destination on the way out and the source on the way in, so the engine
// talks to every server by its own address. The relay sends only to H9's servers and answers the
// master address with their list. LAN discovery (broadcast) is not carried.
//
// The engine reads its disk from memory. Each file in the manifest is there from the start with
// its size; its bytes are fetched the first time the engine reads it, and the engine waits for
// them. The preload list is fetched ahead, several files at a time, so a start does not wait on
// hundreds of single reads.
//
// A server's splash MOTD (docs\H9_MOTD.txt), a picture or a web page in place of TS's text MOTD,
// is shown by this page over the game (motdOverlay), when the engine hands it over.
//
// The server browser's chain (green: havoc9.org vouches for the server, red: it does not) and the scoreboard's
// pictures come from this page's own site, as the engine has no sockets of its own here: chainFeed puts havoc9.org's
// list where the menu reads it, and avatarFeed fetches each player's picture for the engine. warmFeed fetches the
// files a join is about to read, so the join does not hold the page still while each one comes.
//
// Kept in this browser (localStorage): the player's config.cfg without its id lines (withoutIds), the server browser's favourite and
// recent servers,
// the engine's .xash_id and, when no account is signed in, a random H9 client id. A signed-in page
// hands over the account's player id (window.h9webAccount.playerId) at every start, which becomes
// cl_h9_userid instead; it is never kept here. The page talks to nothing but this site and its relay.
// window.h9web holds the engine's log and the module, for the browser's console.
(() => {
  "use strict";

  const DEFAULTS = {
    engine: "engine/", game: "game/", manifest: "manifest.json", preload: "preload.json",
    gamedir: "ts", args: [], commands: [], fonts: [], relay: "relay", master: "192.0.2.1:27010", servers: [],
  };
  const KEY = { config: "h9web.config", xashId: "h9web.xash_id", userId: "h9web.userid", defaults: "h9web.defaults" };
  // the server browser's own lists, files the menu writes beside config.cfg: kept as config.cfg is (saveConfig, playerFiles)
  const LISTS = ["favorite_servers.lst", "history_servers.lst"];
  const LIST_MAX = 65536; // characters; a longer one is not kept
  // the stock name and model changed from Sprayer and gordon to Proletarian and proletarian (2026-11-05); see playerFiles
  const DEFAULTS_NOW = "name-model-2026-11-05";
  const $ = (id) => document.getElementById(id);
  const folder = (path) => new URL(path.endsWith("/") ? path : path + "/", location.href);
  const mb = (n) => (n / 1048576).toFixed(0);
  const store = {
    get(k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
    set(k, v) { try { localStorage.setItem(k, v); } catch (e) { /* private mode: not kept */ } },
  };
  // The id lines of the engine's config.cfg: cl_h9_userid (with an account, its player id, which the
  // page hands over at every start through userid_resolved.cfg) and the h9_clientid last sent. They
  // stay out of the browser's storage, where any script on this site could read them and a later
  // player of this browser would find them.
  const ID_LINES = /^[ \t]*(?:"?cl_h9_userid"?|setinfo[ \t]+"?h9_clientid"?)[ \t][^\n]*\n?/gim;
  const withoutIds = (text) => String(text).replace(ID_LINES, "");

  let settings = DEFAULTS;
  let engineBase = null, gameBase = null, manifest = null, manifestFonts = [], mod = null;
  let manifestLower = null, menuVideo = null;
  // the site's front page: where the game's X, Quit and LEAVE go, as closing H9XASH ends a session
  const HOME = new URL("../index.html", location.href).href;
  let started = false, stopped = false, leaving = false, configKept = null, initTries = 0;
  // the game has quit (quitHome): its engine has shut down, so nothing calls into it any more
  let gone = false;
  // the game files the engine has read: nothing is fetched ahead for them (warmFeed)
  const loadedFiles = new Set();
  const log = [];
  window.h9web = { log, module: () => mod };

  function note(line) {
    log.push(String(line));
    if (log.length > 4000) log.splice(0, 1000);
    console.log(line);
  }

  function say(title, text, detail) {
    $("webclientTitle").textContent = title;
    $("webclientText").textContent = text;
    $("webclientDetail").textContent = detail;
  }

  function status(text) {
    const el = $("stageStatus");
    el.textContent = text;
    el.hidden = !text;
  }

  async function init() {
    try {
      const r = await fetch("settings.json", { cache: "no-cache" });
      if (r.ok) settings = Object.assign({}, DEFAULTS, await r.json());
    } catch (e) { /* the defaults stand */ }
    engineBase = folder(settings.engine);
    gameBase = folder(settings.game);
    const built = await reachable(new URL("xash.js", engineBase)) && await reachable(new URL(settings.manifest, location.href));
    if (!built) {
      // the package can be out of reach for a moment (the site restarting, a new build being put in
      // place): the page looks again every 10 seconds for two minutes before it keeps its own text
      if (++initTries < 12) setTimeout(init, 10000);
      return;
    }
    if (!webgl2()) {
      say("WebGL 2 needed", "This browser cannot draw the game: it offers no WebGL 2.",
        "Use a current Chrome, Edge or Firefox with hardware acceleration turned on.");
      return;
    }
    // H9 accounts (auth.js): PLAY only for a signed-in player; otherwise auth.js offers SIGN IN and CREATE ACCOUNT
    if (window.h9auth && !(await window.h9auth.ready())) return;
    offer();
  }

  async function reachable(url) {
    try {
      let r = await fetch(url, { method: "HEAD", cache: "no-cache" });
      if (r.status === 405 || r.status === 501) r = await fetch(url, { cache: "no-cache" });
      return r.ok;
    } catch (e) {
      return false;
    }
  }

  function webgl2() {
    try {
      const gl = document.createElement("canvas").getContext("webgl2");
      if (!gl) return false;
      // a browser keeps only a few contexts, and the engine's must not be the one it drops
      const lose = gl.getExtension("WEBGL_lose_context");
      if (lose) lose.loseContext();
      return true;
    } catch (e) {
      return false;
    }
  }

  // PLAY starts the game to its main menu, where the server browser lists H9's servers. Each server
  // in settings.json with an address is also a small JOIN link under it, a shortcut that joins it
  // as soon as the game is up.
  function offer() {
    const servers = (settings.servers || []).filter((s) => s && s.address);
    say("Play in your browser", "HAVOC 9 runs in this tab: no download, no install. Find a server in the game's menu, as in H9XASH.",
      "The first start fetches the game files it needs and takes a while; the browser keeps them for the next.");
    const box = $("webclientActions");
    box.textContent = "";
    const play = document.createElement("button");
    play.type = "button";
    play.className = "btn btn-primary";
    play.textContent = "Play";
    play.addEventListener("click", () => launch(null));
    box.appendChild(play);
    inviteField(box);
    if (!servers.length) return;
    const line = document.createElement("p");
    line.className = "dim";
    line.style.cssText = "flex-basis: 100%; margin: 0.5rem 0 0; font-size: 0.85rem;";
    line.append("Or join directly: ");
    servers.forEach((s, i) => {
      if (i) line.append(" \u00b7 ");
      const a = document.createElement("a");
      a.href = "#";
      a.style.color = "var(--orange)";
      a.textContent = String(s.name || s.address);
      a.addEventListener("click", (e) => {
        e.preventDefault();
        launch(s);
      });
      line.appendChild(a);
    });
    box.appendChild(line);
  }

  // A friend's code for their own game (h9_p2p_invite): shown while the site takes browser players there (GET /api/site)
  async function inviteField(box) {
    try {
      const r = await fetch(new URL("../api/site", location.href).href, { cache: "no-cache" });
      const j = r.ok ? await r.json() : null;
      if (!j || !j.friendgames || !j.friendgames.enabled || started) return;
    } catch (e) { return; }
    const form = document.createElement("form");
    form.style.cssText = "flex-basis: 100%; margin: 0.8rem 0 0; display: flex; flex-wrap: wrap; gap: 0.6rem; align-items: center; justify-content: center;";
    const label = document.createElement("label");
    label.className = "dim";
    label.style.fontSize = "0.85rem";
    label.textContent = "Invited to a friend's game?";
    const field = document.createElement("input");
    field.type = "text";
    field.placeholder = "H9-XXXXX-XXXXX";
    field.maxLength = 20;
    field.autocomplete = "off";
    field.spellcheck = false;
    field.setAttribute("aria-label", "Invite code");
    field.style.cssText = "width: 11rem; padding: 0.55rem 0.7rem; background: rgba(0,0,0,0.35); color: inherit; border: 1px solid rgba(255,255,255,0.25); border-radius: 4px; font: inherit; text-transform: uppercase;";
    const go = document.createElement("button");
    go.type = "submit";
    go.className = "btn btn-ghost";
    go.textContent = "Join";
    form.append(label, field, go);
    form.addEventListener("submit", (e) => {
      e.preventDefault();
      const code = field.value.trim();
      if (code) launch({ invite: code });
      else field.focus();
    });
    box.appendChild(form);
  }

  async function launch(server) {
    if (started) return;
    started = true;
    document.documentElement.classList.add("webclient-playing");
    $("stage").hidden = false;
    $("canvas").focus();
    status("Reading the file list");
    try {
      manifest = await readManifest();
      await loadFonts();
      menuVideo = await pickMenuVideo();
      const warm = await preload(menuVideo ? [menuVideo.path] : []);
      status("Loading the engine");
      await addScript(new URL("xash.js", engineBase).href);
      if (typeof window.Xash3D !== "function") throw new Error("xash.js did not define Xash3D");
      keepFramesInHiddenTab();
      status("Starting the engine");
      const m = await window.Xash3D(engineConfig(server, warm));
      if (!mod) mod = m;
    } catch (e) {
      stop("The game could not start: " + (e && e.message ? e.message : e) + ".");
    }
  }

  async function readManifest() {
    const r = await fetch(settings.manifest, { cache: "no-cache" });
    if (!r.ok) throw new Error("the file list answered " + r.status);
    const m = await r.json();
    const files = Array.isArray(m) ? m : m.files;
    if (!Array.isArray(files) || !files.length) throw new Error("the file list is empty");
    manifestFonts = !Array.isArray(m) && Array.isArray(m.fonts) ? m.fonts : [];
    manifestLower = new Map(files.map((f) => [f.path.toLowerCase(), f]));
    return new Map(files.map((f) => [f.path, f]));
  }

  // A game file by its path, as the game spells it: the disk H9XASH comes from does not care for case.
  function findFile(path) {
    return manifest.get(path) || manifestLower.get(path.toLowerCase()) || null;
  }

  // The names in one of h9xash.bat's lists (menu_music.txt, menu_bg_videos.txt): one a line, # a comment.
  function listNames(bytes) {
    return new TextDecoder().decode(bytes).split(/\r?\n/).map((s) => s.trim()).filter((s) => s && s[0] !== "#");
  }

  // The main menu's video, as h9xash.bat picks it: a random line of menu_bg_videos.txt, a file in the
  // game's media folder. menu_bg_video_resolved.cfg hands it to the menu, the engine opens it, and the
  // page decodes it (pageVideo); it is fetched with the preload, so the menu does not wait for it.
  async function pickMenuVideo() {
    try {
      const listFile = findFile(settings.gamedir + "/menu_bg_videos.txt");
      if (!listFile) return null;
      const names = listNames(await fetchBytes(listFile));
      if (!names.length) return null;
      const name = names[Math.floor(Math.random() * names.length)];
      const f = findFile(settings.gamedir + "/media/" + name);
      if (!f) {
        note("page: menu video " + name + " is not in the file list");
        return null;
      }
      return { name, path: f.path };
    } catch (e) {
      note("page: no menu video: " + (e && e.message ? e.message : e));
      return null;
    }
  }

  // The hash in the address makes a changed file a new address, so the browser never mixes an
  // old copy with a new manifest.
  function fileUrl(f) {
    return new URL(f.path.split("/").map(encodeURIComponent).join("/") + "?v=" + (f.hash || f.size), gameBase).href;
  }

  // VGUI text is drawn through a canvas with the fonts the page has. Each entry registers a game
  // font under the family name the game asks for, as fonts.txt maps them on Windows: the manifest's
  // list, made from fonts.txt, unless settings.json gives one. All are loaded before the engine
  // starts, because VGUI draws the letters of a font once, when the font is made.
  async function loadFonts() {
    if (typeof FontFace !== "function") return;
    const list = settings.fonts && settings.fonts.length ? settings.fonts : manifestFonts;
    await Promise.all(list.map(async (x) => {
      const f = x && x.family && manifest.get(x.file);
      if (!f) return;
      try {
        const face = new FontFace(x.family, "url(\"" + fileUrl(f) + "\")", { weight: x.weight || "100 900", style: x.style || "normal" });
        document.fonts.add(await face.load());
      } catch (e) {
        note("page: font " + x.file + " not loaded: " + e.message);
      }
    }));
  }

  async function preload(extra) {
    const warm = new Map();
    let list = [];
    try {
      const r = await fetch(settings.preload, { cache: "no-cache" });
      if (r.ok) list = await r.json();
    } catch (e) { /* no list: every file is read when the engine asks for it */ }
    const todo = (Array.isArray(list) ? list : []).concat(extra || []).map((p) => manifest.get(p)).filter(Boolean);
    const total = todo.reduce((n, f) => n + f.size, 0);
    let next = 0, done = 0;
    const worker = async () => {
      while (next < todo.length) {
        const f = todo[next++];
        try {
          const r = await fetch(fileUrl(f));
          if (r.ok) warm.set(f.path, new Uint8Array(await r.arrayBuffer()));
        } catch (e) { /* read again when the engine asks for it */ }
        done += f.size;
        status("Downloading the game: " + mb(done) + " of " + mb(total) + " MB");
      }
    };
    await Promise.all(Array.from({ length: 6 }, worker));
    return warm;
  }

  function addScript(src) {
    return new Promise((resolve, reject) => {
      const s = document.createElement("script");
      s.src = src;
      s.onload = resolve;
      s.onerror = () => reject(new Error("could not load " + src));
      document.head.appendChild(s);
    });
  }

  function engineConfig(server, warm) {
    const width = Math.max(640, Math.round(window.innerWidth));
    const height = Math.max(480, Math.round(window.innerHeight));
    const config = {
      canvas: $("canvas"),
      // -console as h9xash.bat starts the native game: without it the engine has no console and prints nothing
      arguments: ["-game", settings.gamedir, "-console", "-ref", "webgl2", "-windowed", "-width", String(width), "-height", String(height)]
        .concat(settings.args || []),
      print: note,
      printErr: note,
      locateFile: (name) => new URL(name, engineBase).href,
      net: relayNet(settings.relay),
      friend,
      video: pageVideo(() => config.FS, () => menuVideo && menuVideo.path),
      motd: motdOverlay(),
      travel: travelReach(),
      avatar: avatarFeed(),
      warm: warmFeed(warm),
      audio: audioFeed(),
      preRun: [(m) => mountDisk((m && m.FS) || config.FS, warm)],
      callbacks: {
        gameReady: () => onReady(config, server, warm),
        // the menu's X and Quit, and quit or exit in the console; an error ends here too and stays on screen
        gameQuit: (error) => (error ? stop("The game stopped with an error.") : quitHome()),
        // the menu's minimize button: a page has no window to minimize
        gameMinimize: () => leaveFullscreen(),
      },
      onExit: () => quitHome(),
      onAbort: (what) => stop("The game stopped: " + what + "."),
    };
    return config;
  }

  // The engine's disk: every manifest file as a lazy file, then the player's own files.
  function mountDisk(FS, warm) {
    const own = playerFiles(settings.gamedir);
    const ownLower = new Set(Array.from(own.keys(), (p) => p.toLowerCase()));
    const made = new Set();
    const dirOf = (path) => {
      const dir = "/" + path.split("/").slice(0, -1).join("/");
      if (dir !== "/" && !made.has(dir)) {
        FS.mkdirTree(dir);
        made.add(dir);
      }
      return dir;
    };
    for (const f of manifest.values()) {
      if (!ownLower.has(f.path.toLowerCase())) lazyFile(FS, dirOf(f.path), f.path.split("/").pop(), f, warm);
    }
    for (const [path, text] of own) {
      dirOf(path);
      FS.writeFile("/" + path, text);
    }
    FS.chdir("/");
  }

  // What h9xash.bat writes for each player on Windows, written here for this browser. userconfig.cfg
  // runs these before the menu shows.
  function playerFiles(gd) {
    const own = new Map();
    const account = window.h9webAccount && String(window.h9webAccount.playerId || "").toLowerCase();
    let id = account, from = "this account's player id";
    if (!/^[0-9a-f]{32}$/.test(id || "")) {
      from = "this browser's id";
      id = store.get(KEY.userId);
      if (!/^[0-9a-f]{32}$/.test(id || "")) {
        const b = new Uint8Array(16);
        crypto.getRandomValues(b);
        id = Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
        store.set(KEY.userId, id);
      }
    }
    own.set(gd + "/userid_resolved.cfg", "// Written by the web client from " + from + ".\ncl_h9_userid \"" + id + "\"\nsetinfo \"h9_web\" \"1\"\n");
    // the server browser's one master: the relay answers it with H9's servers. The engine's HTTP
    // server lists (addmasterstatic) cannot be fetched from a page.
    own.set(gd + "/networking_resolved.cfg", "clearmasters\naddmaster " + settings.master + "\n");
    // the menu's music is started by the page once its track is here (startMenuMusic)
    own.set(gd + "/menu_music_resolved.cfg", "");
    // the menu's video, as h9xash.bat writes it (pickMenuVideo)
    own.set(gd + "/menu_bg_video_resolved.cfg", menuVideo ? "ui_background_video_file \"" + menuVideo.name + "\"\n" : "");
    // runs at every start, after config.cfg: H9's colours and the files above, whatever config.cfg holds
    own.set(gd + "/userconfig.d/h9web.cfg", "exec userconfig.cfg\n");
    let cfg = store.get(KEY.config);
    // A config saved while the stock name and model were Sprayer and gordon still says so, and Sprayer was never anyone's choice: it moves to
    // the new stock ones, once. The marker says it was done; after that what is stored is the player's, whatever it holds.
    if (cfg && store.get(KEY.defaults) !== DEFAULTS_NOW) {
      cfg = cfg.replace(/^name "Sprayer"[ \t]*$/m, 'name "Proletarian"').replace(/^model "gordon"[ \t]*$/m, 'model "proletarian"');
      store.set(KEY.config, cfg);
    }
    store.set(KEY.defaults, DEFAULTS_NOW);
    if (cfg) own.set(gd + "/config.cfg", withoutIds(cfg));
    for (const name of LISTS) {
      const list = store.get("h9web." + name);
      if (list) own.set(gd + "/" + name, list);
    }
    const xid = store.get(KEY.xashId);
    if (/^[0-9A-Fa-f]{16}$/.test(xid || "")) own.set(gd + "/.xash_id", xid);
    return own;
  }

  // A file whose bytes arrive the first time the engine reads them. The engine's memory file
  // system reads node.contents and node.usedBytes; until it writes to the file, they come from
  // the preload or from the server.
  function lazyFile(FS, parent, name, f, warm) {
    const node = FS.createFile(parent, name, {}, true, true);
    let bytes = null, used = f.size, loaded = false;
    Object.defineProperties(node, {
      contents: {
        get() {
          if (!loaded) {
            loaded = true;
            loadedFiles.add(f.path);
            bytes = warm.get(f.path) || readNow(f);
            warm.delete(f.path);
            used = bytes.length;
          }
          return bytes;
        },
        set(v) { loaded = true; loadedFiles.add(f.path); bytes = v; },
        configurable: true,
      },
      usedBytes: {
        get() { return used; },
        set(v) { used = v; },
        configurable: true,
      },
    });
  }

  // The main thread can only read synchronously as text, so the bytes travel as a
  // user-defined charset, one character per byte.
  function readNow(f) {
    const began = performance.now();
    const x = new XMLHttpRequest();
    x.open("GET", fileUrl(f), false);
    x.overrideMimeType("text/plain; charset=x-user-defined");
    try {
      x.send(null);
    } catch (e) {
      note("page: " + f.path + " could not be read: " + e.message);
      return new Uint8Array(0);
    }
    if (x.status !== 200) {
      note("page: " + f.path + " answered " + x.status);
      return new Uint8Array(0);
    }
    const text = x.responseText, out = new Uint8Array(text.length);
    for (let i = 0; i < text.length; i++) out[i] = text.charCodeAt(i) & 255;
    const waited = performance.now() - began;
    if (waited > 250) note("page: waited " + Math.round(waited) + " ms for " + f.path);
    return out;
  }

  // The engine calls this at the end of its start, with the main menu up. The module object may not
  // be handed back yet.
  function onReady(config, server, warm) {
    status("");
    const run = () => {
      const m = mod || (typeof config.ccall === "function" ? config : null);
      if (!m) return setTimeout(run, 100);
      mod = m;
      try {
        const xid = m.FS.readFile("/" + settings.gamedir + "/.xash_id", { encoding: "utf8" }).trim();
        if (/^[0-9A-Fa-f]{16}$/.test(xid)) store.set(KEY.xashId, xid);
      } catch (e) { /* the engine has not written one */ }
      setInterval(() => saveConfig(true), 15000);
      for (const c of settings.commands || []) command(c);
      chainFeed();
      if (server && server.invite) {
        friend.invite(server.invite);
        command("h9_web_friend"); // the game's library waits for the answer and connects
      } else if (server) command("connect " + server.address);
      else startMenuMusic(warm);
    };
    run();
  }

  // The main menu's music, as h9xash.bat starts it: a random track from menu_music.txt. A track is
  // up to 20 MB, so it is fetched in the background and started once it is here; the menu never
  // waits for it, and its file is read from memory.
  async function startMenuMusic(warm) {
    try {
      const listFile = findFile(settings.gamedir + "/menu_music.txt");
      if (!listFile) return;
      const names = listNames(await fetchBytes(listFile));
      if (!names.length) return;
      const name = names[Math.floor(Math.random() * names.length)];
      const f = findFile(settings.gamedir + "/sound/music/" + name);
      if (!f) return;
      warm.set(f.path, await fetchBytes(f, "low"));
      if (stopped) return;
      command("mp3 loop sound/music/" + name);
      note("page: menu music " + name);
    } catch (e) {
      note("page: no menu music: " + (e && e.message ? e.message : e));
    }
  }

  async function fetchBytes(f, priority) {
    const r = await fetch(fileUrl(f), priority ? { priority } : undefined);
    if (!r.ok) throw new Error(f.path + " answered " + r.status);
    return new Uint8Array(await r.arrayBuffer());
  }

  // Queued: it runs in the engine's next frame, never inside another command; nothing once the game has quit.
  function command(text) {
    if (gone) return;
    try { mod.ccall("Cbuf_AddText", null, ["string"], [text + "\n"]); } catch (e) { note("page: " + e.message); }
  }

  // config.cfg is memory here. The engine writes it on host_writeconfig; the copy it wrote last is
  // kept in the browser, without its id lines, and put back on the next start.
  function saveConfig(ask) {
    if (!mod || stopped) return;
    try {
      const text = withoutIds(mod.FS.readFile("/" + settings.gamedir + "/config.cfg", { encoding: "utf8" }));
      if (text !== configKept) {
        store.set(KEY.config, text);
        configKept = text;
      }
    } catch (e) { /* not written yet */ }
    for (const name of LISTS) {
      let list = "";
      try {
        list = mod.FS.readFile("/" + settings.gamedir + "/" + name, { encoding: "utf8" });
      } catch (e) { /* none: the menu deletes a list with its last server */ }
      if (list.length <= LIST_MAX && list !== (store.get("h9web." + name) || "")) store.set("h9web." + name, list);
    }
    if (ask) command("host_writeconfig");
  }

  function stop(text) {
    if (stopped) return;
    saveConfig(false);
    stopped = true;
    if (document.exitPointerLock) document.exitPointerLock();
    status(text + " Reload the page to play again, or LEAVE for the front page.");
  }

  // The game quit by itself (the menu's X or Quit, quit or exit in the console): the engine has shut down
  // and freed its memory, though the module stays loaded for the page. From here the page calls into it no
  // more (command, disconnectNow, LEAVE): a command it ran now would free the last one's arguments again.
  // Then the front page, with the config.cfg the engine wrote as it shut down kept first.
  function quitHome() {
    gone = true;
    goHome();
  }

  // Back to the site's front page, as closing H9XASH ends a session: the player's config.cfg, which the
  // engine writes as it shuts down, is kept first, and nothing asks whether to leave the page.
  function goHome() {
    saveConfig(false);
    leaving = true;
    location.href = HOME;
  }

  // The browser's version of minimizing: out of full screen, the mouse given back.
  function leaveFullscreen() {
    if (document.fullscreenElement && document.exitFullscreen) document.exitFullscreen().catch(() => {});
    if (document.exitPointerLock) document.exitPointerLock();
  }

  // The engine's videos (the main menu's background, engine-h9-webmenu.patch): the browser build has no
  // FFmpeg, so the page decodes them. An AVI of Motion-JPEG frames, as H9's menu video is, is a row of
  // complete JPEG pictures, which the browser decodes itself. Any other AVI is refused and the menu
  // keeps its colour background (the packer re-encodes such a menu video to MJPEG when it can).
  // open(path) answers { handle, width, height }, frame() writes the picture due now into the engine's
  // memory as RGBA when it is a new one, and the menu's video loops at the AVI's own frame rate. A startup video (one that
  // media/StartupVids.txt names: ts_intro.avi) plays once, and frame() answers -1 when it is over so the engine goes on to the menu.
  // Every other video is the menu's. It is the one the page picked, whatever name the menu asks for: the menu opens its video on its
  // first frame, before userconfig.cfg's "wait 4" lets menu_bg_video_resolved.cfg name the pick, so it asks for its default or the last
  // visit's. It must never end: the menu draws nothing behind its texts for a video that is over, and they pile up on the last picture.
  function pageVideo(fs, menuPath) {
    const videos = new Map();
    let next = 1;
    const AHEAD = 6; // pictures decoded ahead of the one due; a 1280 x 720 one is 3.7 MB

    function startupVideos() {
      try {
        const text = fs().readFile("/" + settings.gamedir + "/media/StartupVids.txt", { encoding: "utf8" });
        return text.toLowerCase().split(/\s+/).filter(Boolean).map((n) => n.split(/[\\/]/).pop());
      } catch (e) {
        return [];
      }
    }

    // Decodes picture i once; until it is here the menu keeps the one before it.
    function decode(v, i) {
      if (v.pictures.has(i)) return;
      v.pictures.set(i, null);
      const [at, size] = v.frames[i];
      createImageBitmap(new Blob([v.bytes.subarray(at, at + size)], { type: "image/jpeg" })).then((p) => {
        if (v.closed || !v.pictures.has(i)) p.close();
        else v.pictures.set(i, p);
      }).catch((e) => {
        if (!v.failed) note("page: " + v.path + ": a frame could not be decoded: " + e.message);
        v.failed = true;
      });
    }

    function readAvi(b) {
      const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
      const tag = (o) => String.fromCharCode(b[o], b[o + 1], b[o + 2], b[o + 3]);
      if (b.length < 12 || tag(0) !== "RIFF" || tag(8) !== "AVI ") return null;
      const avi = { width: 0, height: 0, frameUs: 100000, frames: [] };
      const walk = (start, end) => {
        for (let o = start; o + 8 <= end;) {
          const id = tag(o), size = dv.getUint32(o + 4, true), body = o + 8;
          if (body + size > end) break;
          if (id === "LIST") walk(body + 4, body + size);
          else if (id === "avih" && size >= 40) {
            avi.frameUs = dv.getUint32(body, true) || avi.frameUs;
            avi.width = dv.getUint32(body + 32, true);
            avi.height = dv.getUint32(body + 36, true);
          } else if (/^\d\dd[cb]$/.test(id) && size > 4 && b[body] === 0xFF && b[body + 1] === 0xD8) {
            avi.frames.push([body, size]);
          }
          o = body + size + (size & 1);
        }
      };
      walk(12, b.length);
      return avi;
    }

    return {
      open(path) {
        const loop = !startupVideos().includes(path.split("/").pop().toLowerCase());
        const read = (p) => {
          try {
            const bytes = fs().readFile(p[0] === "/" ? p : "/" + p);
            const avi = readAvi(bytes);
            if (avi && avi.frames.length && avi.width > 0 && avi.height > 0) return { bytes, avi, path: p };
          } catch (e) {
            return null;
          }
          note("page: " + p + " is not a Motion-JPEG AVI");
          return null;
        };
        const picked = loop && menuPath ? menuPath() : null;
        const got = (picked && read(picked)) || read(path);
        if (!got) {
          if (loop) note("page: no menu video; the menu keeps its colour background");
          return null;
        }
        const { bytes, avi } = got;
        const v = { path: got.path, bytes, frames: avi.frames, count: avi.frames.length, frameMs: avi.frameUs / 1000, pictures: new Map(), start: 0, last: -1, ctx: null, black: false, closed: false, failed: false, loop };
        for (let i = 0; i < Math.min(AHEAD, v.count); i++) decode(v, i);
        const handle = next++;
        videos.set(handle, v);
        return { handle, width: avi.width, height: avi.height };
      },
      frame(handle, heap, dst, width, height) {
        const v = videos.get(handle);
        if (!v) return false;
        const now = performance.now();
        if (!v.ctx) {
          const c = document.createElement("canvas");
          c.width = width;
          c.height = height;
          v.ctx = c.getContext("2d", { willReadFrequently: true });
        }
        const put = () => {
          heap.set(v.ctx.getImageData(0, 0, width, height).data, dst);
          return true;
        };
        // until its first picture is here, or if none can be decoded, the menu has black behind it and not its own last frame
        if (v.loop && v.last < 0 && !v.black && !v.pictures.get(0)) {
          v.black = true;
          v.ctx.fillRect(0, 0, width, height);
          return put();
        }
        // the clock starts with the first picture
        if (!v.start) {
          if (!v.pictures.get(0) && !v.failed) return false;
          v.start = now;
        }
        const n = Math.floor((now - v.start) / v.frameMs);
        if (!v.loop && n >= v.count) return -1;
        const i = n % v.count;
        // the pictures due next are decoded, the ones gone by are let go
        for (let k = 0; k < Math.min(AHEAD, v.count); k++) if (v.loop || i + k < v.count) decode(v, (i + k) % v.count);
        for (const [k, p] of v.pictures) {
          if ((k - i + v.count) % v.count < AHEAD) continue;
          if (p) p.close();
          v.pictures.delete(k);
        }
        const picture = v.pictures.get(i);
        if (i === v.last || !picture) return false;
        v.last = i;
        v.ctx.drawImage(picture, 0, 0, width, height);
        return put();
      },
      close(handle) {
        const v = videos.get(handle);
        if (!v) return;
        v.closed = true;
        v.pictures.forEach((p) => p && p.close());
        videos.delete(handle);
      },
    };
  }

  // h9_travel (engine-h9-travel.patch, docs\H9_COMMUNITIES.txt section 9): a community portal's
  // offer to send the player to another server, which the engine shows as its own YES/NO prompt.
  // Through the relay the page reaches only H9's listed servers, so the engine asks first:
  // reachable(address) answers true for one of them, false for any other address, and nothing
  // until the list has arrived (the relay then decides). The list is /api/servers, the one the
  // SERVERS page shows, read when the game starts and every minute after; the JOIN links of
  // settings.json count too.
  function travelReach() {
    let listed = null;
    const api = new URL("../api/servers", location.href).href;
    const read = async () => {
      try {
        const r = await fetch(api, { cache: "no-cache" });
        if (!r.ok) return;
        const j = await r.json();
        const set = new Set();
        for (const s of (j && Array.isArray(j.servers) ? j.servers : [])) {
          if (s && typeof s.address === "string") set.add(s.address);
        }
        for (const s of settings.servers || []) {
          if (s && typeof s.address === "string") set.add(s.address);
        }
        listed = set;
      } catch (e) { /* the last list stands, or none */ }
    };
    read();
    setInterval(read, 60000);
    return {
      reachable(address) {
        if (!listed) return undefined;
        return listed.has(String(address));
      },
    };
  }

  // A friend's game on their own PC (h9web/lib/friendgames.js), by an invite code or with the player's group. The site says yes with a
  // ticket, good for half a minute and once; the ticket is the first message on a WebSocket of its own, which then belongs to that one
  // game. Its address is made up by the site: the engine connects to it, and what the engine sends there goes on that socket and
  // nothing else does (relayNet asks takes() for every datagram). The game's library asks state() (reTS cl_dll/h9_travel.cpp): "" or
  // "wait|why", "go|address|name", "in|address|name", "no|why", "over|why|1" (1: back() may lead in again). The ticket is never shown,
  // logged or kept.
  const FRIEND_WHY = {
    4440: "The way into this game was not open any more", 4441: "This game has ended, or it does not answer", 4442: "The host has removed you",
    4443: "The host takes no browser players", 4444: "This game has no room for another browser player", 4445: "You joined again from another tab",
    4446: "Browser players cannot join friends' games now", 4408: "The connection was silent for too long", 4429: "The connection sent too much",
    4447: "This game has no traffic left for browser players today", 4448: "Moderators and admins cannot join friends' games in the browser",
    4449: "The host has banned you from their games", 4450: "You are out of this game",
    4401: "You are signed out", 4403: "This account is suspended",
  };
  const friend = (() => {
    let state = "", ws = null, at = null, sock = null, turn = 0;
    let asked = false; // this page asked for a game, and the library has not heard it yet
    let last = null; // the way into the last game, for back(): its code, or "group"
    let inside = false; // the engine may still hold something of a friend's game: until it is connected elsewhere
    const clean = (t) => String(t || "").replace(/[^\x20-\x7e]|[|"';]/g, " ").trim().slice(0, 120);
    const set = (kind, ...more) => { state = [kind, ...more.map(clean)].join("|"); };
    const post = async (path, body) => {
      const r = await fetch(new URL("../api/" + path, location.href).href, { method: "POST", credentials: "same-origin", headers: { "content-type": "application/json" }, body: JSON.stringify(body) });
      let j = null;
      try { j = await r.json(); } catch (e) { /* no JSON: the status says enough */ }
      return { status: r.status, json: j || {} };
    };
    const drop = () => {
      const old = ws;
      // what that game sent and the engine has not read is thrown away
      if (sock) sock.inbox.length = 0;
      ws = null;
      at = null;
      sock = null;
      if (old) { try { old.close(); } catch (e) { /* closed */ } }
    };

    // The ticket's socket. The first answer is six bytes, the address of the game
    function open(ticket, name) {
      drop();
      const url = new URL(wsUrl(settings.relay || "relay"));
      url.searchParams.set("friend", "1");
      const w = new WebSocket(url.href);
      let joined = false;
      w.binaryType = "arraybuffer";
      ws = w;
      w.onopen = () => { w.send(ticket); ticket = ""; };
      w.onmessage = (e) => {
        if (w !== ws || !(e.data instanceof ArrayBuffer) || e.data.byteLength < 6) return;
        const p = new Uint8Array(e.data);
        if (!joined) {
          joined = true;
          at = p.slice(0, 6);
          inside = true;
          set("go", at.slice(0, 4).join(".") + ":" + ((at[4] << 8) | at[5]), name);
          return;
        }
        if (sock && !sock.closed && sock.inbox.length < 1024) sock.inbox.push(p);
      };
      w.onclose = (e) => {
        if (w !== ws) return;
        drop();
        note("net: the friend's game closed the way, code " + e.code);
        const lost = !FRIEND_WHY[e.code] || e.code === 4450 || e.code === 4408;
        if (joined) set("over", FRIEND_WHY[e.code] || "The connection to this game was lost", lost ? "1" : "");
        else set("no", FRIEND_WHY[e.code] || "The connection to this game was lost");
        if (!lost) last = null;
      };
    }

    return {
      state: () => state,
      // in a friend's game, on the way there or out, or out and not connected anywhere else yet
      here: () => inside || !!at || /^(go|in|over)\|/.test(state),
      // the game is connected to another server
      elsewhere() { if (!at) inside = false; },
      // true once after invite(): a server can send the library's command, this page's word it cannot
      asked() { const a = asked; asked = false; return a; },
      // the game has read "go" and connects
      taken() { if (state.startsWith("go|")) state = "in" + state.slice(2); },
      // the game has read "no" or "over", or left
      leave() { turn++; drop(); state = ""; },
      // with the group: asked again every few seconds until the leader's game is up, two minutes at most
      async follow() {
        const mine = ++turn, until = Date.now() + 120000;
        drop();
        last = "group";
        set("wait", "Waiting for your leader's game");
        while (mine === turn) {
          let wait = 5;
          try {
            const r = await post("presence/arp/my/follow-web", {});
            if (mine !== turn) return;
            const j = r.json;
            if (r.status === 200 && j.state === "in") return open(String(j.ticket), j.name);
            if (r.status === 200 && j.state === "no") return set("no", j.why);
            if (r.status !== 200 && r.status !== 429) return set("no", "HAVOC 9 does not let this game follow now");
            if (j.why) set("wait", j.why);
            wait = Math.min(15, Math.max(2, Number(j.seconds) || 5));
          } catch (e) { /* asked again */ }
          if (Date.now() > until) return set("no", "Your leader's game did not open in time");
          await new Promise((res) => setTimeout(res, wait * 1000));
        }
      },
      // by a host's code
      async invite(code) {
        const mine = ++turn;
        drop();
        asked = true;
        last = String(code);
        set("wait", "Asking for the way into your friend's game");
        let r = null;
        try { r = await post("p2p/web/invite", { code: String(code) }); } catch (e) { /* told below */ }
        if (mine !== turn) return;
        if (r && r.status === 200 && r.json.ok) return open(String(r.json.ticket), r.json.name);
        set("no", (r && r.json.message) || "HAVOC 9 does not answer. Try again in a moment");
      },
      // into the game that was lost, for as long as the site lets this player back. false: there is none
      back() {
        if (!last || at) return false;
        if (last === "group") this.follow();
        else this.invite(last);
        asked = false;
        return true;
      },
      // relayNet: a datagram for the friend's game goes on its socket. true: taken
      takes(from, frame) {
        if (!at) return false;
        for (let i = 0; i < 6; i++) if (frame[i] !== at[i]) return false;
        sock = from;
        if (ws && ws.readyState === WebSocket.OPEN && ws.bufferedAmount < 262144) ws.send(frame);
        return true;
      },
    };
  })();

  // The server browser's chain, which the game on a PC draws from havoc9.org's list (engine cl_h9auth.c,
  // docs\H9_PRESENCE.txt section 4d): green beside a server the site vouches for, red beside every other. The engine
  // has no sockets here, so the page reads GET /api/presence/servers/auth when the game is up and every 30 seconds,
  // and sets the two cvars the menu reads: _h9srv, " <address>=<o|r|m> ... ", and _h9srv_gen, which stays unset until
  // an answer has been read and then counts the answers that changed the list. The menu runs h9_servers on each
  // refresh; here the page keeps the list current, so that command waits a frame and does nothing. A site with no
  // such list leaves both unset, and the menu draws no chain.
  function chainFeed() {
    const api = new URL("../api/presence/servers/auth", location.href).href;
    let gen = 0, kept = null;
    command('alias h9_servers "wait"');
    const read = async () => {
      if (gone) return;
      try {
        const r = await fetch(api, { cache: "no-cache" });
        if (!r.ok) return;
        const list = chainList(await r.text());
        if (list === null || list === kept) return;
        kept = list;
        gen++;
        command('set _h9srv "' + list + '"');
        command("set _h9srv_gen " + gen);
      } catch (e) { /* the list as it was stands */ }
    };
    read();
    setInterval(read, 30000);
  }

  // " <address>=<c> <address>=<c> " from the site's answer: the line "H9SRV 1", then "<address> ok|rp|mod" for each server
  // it names (c is o, r or m). Null when the answer is anything else. A line that is not a.b.c.d:port and a verdict is
  // skipped, and the list ends at a whole entry before it would outgrow one command line (the engine drops a line of
  // 2047 characters or more).
  function chainList(text) {
    const lines = String(text).split("\n").map((l) => l.replace(/\r$/, ""));
    if (lines[0] !== "H9SRV 1") return null;
    let list = " ";
    for (const line of lines.slice(1)) {
      const m = /^((\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3}):(\d{1,5})) (ok|rp|mod)$/.exec(line);
      if (!m || [m[2], m[3], m[4], m[5]].some((n) => Number(n) > 255) || Number(m[6]) < 1 || Number(m[6]) > 65535) continue;
      const entry = m[1] + "=" + m[7][0] + " ";
      if (list.length + entry.length > 1800) break;
      list += entry;
    }
    return list;
  }

  // The scoreboard's pictures (engine cl_avatar.c, docs\PLAYER_LIMIT_128.txt 11.7). The engine names a slot's account and
  // the version of its picture (Module.avatar.want); the page fetches that 64 x 64 PNG from its own site, writes it where
  // the engine reads it (downloads/h9avatars/web_<account>_<version>.png) and runs h9_avatar_page for each slot waiting for
  // it. A picture written once stays for the session, so a map change asks for nothing. One that cannot be fetched is tried
  // again 15 seconds, one minute and five minutes later; the engine's next word on the slot, which each map brings, starts it
  // over.
  function avatarFeed() {
    const base = new URL("../api/presence/avatar/", location.href).href;
    const waiting = new Map(); // "account_version" -> the slots that wait for it
    const tries = new Map();
    const PNG = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
    const fetchOne = async (key, account, version) => {
      let bytes = null;
      try {
        const r = await fetch(base + account + "/" + version + ".png", { cache: "force-cache" });
        if (r.ok) {
          const b = new Uint8Array(await r.arrayBuffer());
          // a PNG the engine would take: 32 KB at most
          if (b.length >= 33 && b.length <= 32768 && PNG.every((x, i) => b[i] === x)) bytes = b;
        }
      } catch (e) { /* tried again below */ }
      const slots = waiting.get(key);
      if (!slots) return;
      if (bytes && mod && !gone) {
        try {
          const dir = "/" + settings.gamedir + "/downloads/h9avatars";
          mod.FS.mkdirTree(dir);
          mod.FS.writeFile(dir + "/web_" + key + ".png", bytes);
          waiting.delete(key);
          tries.delete(key);
          for (const slot of slots) command("h9_avatar_page " + slot + " " + account + " " + version);
          return;
        } catch (e) { note("page: picture " + key + " could not be kept: " + e.message); }
      }
      const n = (tries.get(key) || 0) + 1;
      tries.set(key, n);
      if (n > 3 || gone) {
        waiting.delete(key);
        tries.delete(key);
        return;
      }
      setTimeout(() => fetchOne(key, account, version), [15000, 60000, 300000][n - 1]);
    };
    return {
      want(slot, account, version) {
        if (![slot, account, version].every(Number.isSafeInteger) || account <= 0 || version < 0) return;
        const key = account + "_" + version;
        const slots = waiting.get(key);
        if (slots) {
          slots.add(slot);
          return;
        }
        waiting.set(key, new Set([slot]));
        fetchOne(key, account, version);
      },
    };
  }

  // The game's sound, on the audio thread. SDL plays the engine's sound through a ScriptProcessorNode, which runs on this page's main thread,
  // the thread every game frame runs on: a frame in progress, or the browser's own work for a key held down, held the callback, and the sound
  // crackled and hung until the key was let go. The engine (platform/sdl2/s_sdl2.c) hands its mixed sound to this instead. push(from, pcm) is
  // the stream's frames from `from` on (the mixer paints about 0.2 s ahead of what is playing), position() is how many frames the audio
  // thread has played, and h9audio.js, an AudioWorklet, plays them: a thread of its own. init() answers false where the browser has no
  // AudioWorklet (or this is not a secure context), and the engine then uses SDL's device as it always did. stats() is for the tests.
  const AUDIO_VERSION = "3"; // bumped when h9audio.js changes: the browser would keep the old file otherwise
  function audioFeed() {
    let ctx = null, node = null, f0 = null, down = false, pendingFrames = 0;
    const pending = []; // [from, Float32Array] pushed before the worklet had begun
    const stats = { played: 0, starved: 0, pushed: 0 };
    let pushes = 0; // push() calls the engine has made
    const supported = () => typeof AudioContext !== "undefined" && typeof AudioWorkletNode !== "undefined" && window.isSecureContext;
    const wake = () => { if (ctx && ctx.state === "suspended") ctx.resume().catch(() => {}); };
    const send = (from, pcm) => node.port.postMessage({ pos: from, pcm }, [pcm.buffer]);
    const position = () => (f0 === null || !ctx ? 0 : Math.max(0, Math.floor(ctx.currentTime * ctx.sampleRate) - f0));
    return {
      init(rate, channels) {
        if (ctx || down || channels !== 2 || !supported()) return false;
        try {
          ctx = new AudioContext({ sampleRate: rate, latencyHint: "interactive" });
        } catch (e) {
          ctx = null;
          return false;
        }
        ctx.audioWorklet.addModule(new URL("h9audio.js?v=" + AUDIO_VERSION, location.href).href).then(() => {
          if (down) return;
          node = new AudioWorkletNode(ctx, "h9-out", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { frames: 65536 } });
          node.port.onmessage = (e) => {
            const m = e.data;
            if (m.started !== undefined) {
              f0 = m.started;
              for (const [from, pcm] of pending) send(from, pcm);
              pending.length = 0;
              pendingFrames = 0;
            }
            if (m.stats) Object.assign(stats, m.stats);
          };
          node.connect(ctx.destination);
          wake();
        }).catch((e) => note("page: the audio worklet did not start: " + (e && e.message ? e.message : e)));
        // an AudioContext made before any input starts suspended: the first press or click starts it
        for (const type of ["pointerdown", "keydown"]) window.addEventListener(type, wake, { capture: true, passive: true });
        return true;
      },
      position,
      // the count of played frames starts over at 0: the engine counts them in an int, and was about to run out of it
      rebase() {
        if (!node || f0 === null) return;
        f0 += position();
        pending.length = 0;
        pendingFrames = 0;
        node.port.postMessage({ base: f0 });
      },
      push(from, pcm) {
        if (down) return;
        pushes++;
        if (node && f0 !== null) {
          send(from, pcm);
          return;
        }
        pending.push([from, pcm]);
        pendingFrames += pcm.length >> 1;
        while (pendingFrames > 88200 && pending.length) pendingFrames -= pending.shift()[1].length >> 1;
      },
      flush() {
        pending.length = 0;
        pendingFrames = 0;
        if (node) node.port.postMessage({ flush: true });
      },
      activate(on) {
        if (ctx && !down) (on ? ctx.resume() : ctx.suspend()).catch(() => {});
      },
      close() {
        down = true;
        pending.length = 0;
        try {
          if (node) node.disconnect();
          if (ctx) ctx.close();
        } catch (e) { /* closed already */ }
        node = ctx = null;
      },
      stats: () => ({ mode: ctx ? "worklet" : "none", state: ctx ? ctx.state : "none", rate: ctx ? ctx.sampleRate : 0, queued: pendingFrames, position: position(), pushes, ...stats }),
    };
  }

  // A join reads hundreds of game files in one engine call (CL_PrecacheResources), and a file here is a fetch the engine waits
  // for, so the page stood still, with no frame, no sound and no key, for as long as all of them took: 499 files and 269 MB
  // on 2026-11-04, one 46 second stop. The engine (cl_h9warm.c) hands over the files that call will read as soon as the server's
  // resource list is in. The page fetches them in parallel, in the order given, into the memory the preload uses (warm), shows
  // what it is fetching in a box over the game (downloadBox), and the precache then finds them here. want(list) starts it (a name
  // on each line: the file as the server named it, sounds with their sound/); state() is 0 while it fetches and 1 when it is
  // done; done(), total() and kb() count; cancel() drops what has not started. A file it cannot fetch is read when the engine
  // asks, as before.
  function warmFeed(warm) {
    let queue = [], active = 0, live = 0, done = 0, total = 0, bytes = 0, run = 0;
    const LANES = 5; // a browser keeps six connections to a host: one stays free for the reads the engine still makes itself
    const box = downloadBox();
    const now = new Map(); // the files being fetched: path -> { size, got }

    // a file's bytes as they come, so the box shows each one's progress
    async function grab(f, entry, onBytes) {
      const r = await fetch(fileUrl(f));
      if (!r.ok) throw new Error(f.path + " answered " + r.status);
      if (!r.body || !r.body.getReader) {
        const all = new Uint8Array(await r.arrayBuffer());
        entry.got = all.length;
        onBytes(all.length);
        return all;
      }
      const reader = r.body.getReader(), chunks = [];
      let n = 0;
      for (;;) {
        const { done: end, value } = await reader.read();
        if (end) break;
        chunks.push(value);
        n += value.length;
        entry.got = n;
        onBytes(value.length);
      }
      const out = new Uint8Array(n);
      let at = 0;
      for (const c of chunks) { out.set(c, at); at += c.length; }
      return out;
    }

    const pump = () => {
      while (active < LANES && queue.length) {
        const f = queue.shift(), mine = run;
        const entry = { size: f.size, got: 0 };
        now.set(f.path, entry);
        active++;
        live++;
        grab(f, entry, (n) => { if (mine === run) { bytes += n; box.bytes(n); } }).then((got) => {
          if (mine === run && !loadedFiles.has(f.path)) warm.set(f.path, got);
        }).catch((e) => note("page: " + f.path + " not fetched ahead: " + e.message)).finally(() => {
          active--;
          now.delete(f.path);
          if (mine === run) { live--; done++; }
          if (mine === run && !live && !queue.length) box.end();
          pump();
        });
      }
    };
    return {
      want(text) {
        run++;
        queue = [];
        live = done = total = bytes = 0;
        now.clear();
        const seen = new Set();
        let size = 0;
        for (const name of String(text).split("\n")) {
          if (!name) continue;
          const f = findFile(settings.gamedir + "/" + name) || findFile("valve/" + name);
          if (!f || seen.has(f.path) || warm.has(f.path) || loadedFiles.has(f.path)) continue;
          seen.add(f.path);
          queue.push(f);
          size += f.size;
        }
        total = queue.length;
        if (!total) return;
        box.begin(total, size, () => ({ done, total, active: [...now.entries()] }));
        pump();
      },
      state: () => (live || queue.length ? 0 : 1),
      done: () => done,
      total: () => total,
      kb: () => Math.round(bytes / 1024),
      cancel() { run++; queue = []; live = 0; now.clear(); box.end(); },
    };
  }

  // The box over the game while a join's files come: the same kind of box as the first download's text, with what it is
  // fetching (each file's name, size and progress), the whole of it as a bar, megabytes done and left, and the time that
  // takes at the speed of the last few seconds. It never takes a click or a key.
  function downloadBox() {
    let el = null, timer = 0, totalBytes = 0, gotBytes = 0, files = 0, view = null;
    const marks = []; // [time, bytes] over the last seconds, for the speed
    const size = (n) => (n >= 1048576 ? (n / 1048576).toFixed(n >= 10485760 ? 0 : 1) + " MB" : Math.max(1, Math.round(n / 1024)) + " KB");
    const css = ".webclient-download{width:min(36rem,92vw);text-align:left;pointer-events:none;z-index:6}" +
      ".webclient-download .dl-title{letter-spacing:.12em;font-size:.8rem;margin-bottom:.6rem}" +
      ".webclient-download .dl-bar{height:.55rem;border:1px solid var(--border);background:rgba(255,255,255,.06);margin:.25rem 0}" +
      ".webclient-download .dl-bar>i{display:block;height:100%;width:0;background:var(--purple,#8c3fc8)}" +
      ".webclient-download .dl-line{font-size:.78rem;opacity:.85;margin:.15rem 0 .6rem}" +
      ".webclient-download .dl-file{font-size:.72rem;display:grid;grid-template-columns:1fr auto;gap:0 .75rem;margin:.1rem 0;opacity:.9}" +
      ".webclient-download .dl-file .dl-bar{grid-column:1/3;height:.3rem;margin:.05rem 0 .3rem}" +
      ".webclient-download .dl-name{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}";
    const build = () => {
      const style = document.createElement("style");
      style.textContent = css;
      document.head.appendChild(style);
      el = document.createElement("div");
      el.className = "webclient-status webclient-download";
      el.hidden = true;
      $("stage").appendChild(el);
    };
    const speed = () => {
      const t = performance.now();
      marks.push([t, gotBytes]);
      while (marks.length > 2 && t - marks[0][0] > 6000) marks.shift();
      const a = marks[0], b = marks[marks.length - 1];
      return b[0] > a[0] ? ((b[1] - a[1]) * 1000) / (b[0] - a[0]) : 0;
    };
    const time = (s) => (s < 90 ? Math.max(1, Math.round(s)) + " s" : Math.round(s / 60) + " min");
    const render = () => {
      if (!el || !view) return;
      const v = view();
      const pct = totalBytes ? Math.min(100, (100 * gotBytes) / totalBytes) : 0;
      const bps = speed();
      const left = bps > 50000 ? " &middot; about " + time((totalBytes - gotBytes) / bps) + " left" : "";
      const rows = v.active.slice(0, 5).map(([path, e]) =>
        '<div class="dl-file"><span class="dl-name"></span><span>' + size(e.got) + " of " + size(e.size) + '</span><div class="dl-bar"><i style="width:' + (e.size ? Math.min(100, (100 * e.got) / e.size) : 0).toFixed(0) + '%"></i></div></div>');
      el.innerHTML = '<div class="dl-title">DOWNLOADING THE GAME FILES FOR THIS SERVER</div>' +
        '<div class="dl-bar"><i style="width:' + pct.toFixed(1) + '%"></i></div>' +
        '<div class="dl-line">' + v.done + " of " + v.total + " files &middot; " + size(gotBytes) + " of " + size(totalBytes) +
        " &middot; " + size(Math.max(0, totalBytes - gotBytes)) + " to go" + left + "</div>" + rows.join("");
      // names go in as text, never as markup
      const names = el.querySelectorAll(".dl-name");
      v.active.slice(0, 5).forEach(([path], i) => { if (names[i]) names[i].textContent = path.replace(/^(ts|valve)\//, ""); });
    };
    return {
      begin(files_, bytes_, getView) {
        if (!el) build();
        totalBytes = bytes_;
        gotBytes = 0;
        files = files_;
        view = getView;
        marks.length = 0;
        el.hidden = false;
        if (!timer) timer = setInterval(render, 250);
        render();
      },
      bytes(n) { gotBytes += n; },
      end() {
        if (timer) { clearInterval(timer); timer = 0; }
        view = null;
        if (el) el.hidden = true;
      },
    };
  }

  // A server's splash MOTD (docs\H9_MOTD.txt): at join, a server running h9_motd.sma asks for a
  // picture or a web page in place of TS's text MOTD. The engine (engine-h9-motd.patch) checks the
  // message and the player's cl_h9_motd, holds the text MOTD and hands the splash here through
  // Module.motd: show({ type, image, page, title }) answers true when it will show it, hide()
  // takes it down. Once it is on screen the page runs h9_motd_result 1; when it cannot be shown,
  // h9_motd_result 0, and the engine shows the text MOTD instead (it does the same after 10 s
  // without an answer).
  //   A picture is fetched by the browser with no referrer and shown once it has loaded, and only
  // up to MAX_SIDE pixels a side. A page is shown in a sandboxed frame: its scripts, forms and links
  // work (a link opens in a new tab, only on the player's click), but it runs as an opaque origin,
  // with no access to this page, to this site's cookies or to its own storage, no referrer, none of
  // the browser's permissions (camera, microphone, location, full screen and the like) and no
  // dialogs; where the browser offers it, the frame is credentialless as well. Its host is always
  // on screen, and OPEN PAGE shows the whole address before a second click opens it in a new tab.
  //   An address must be https with a host name (no IP address, no user name, no private network
  // name such as .local or .lan), and one on this site itself only under /motd/: anything else here
  // would be fetched with the player's sign-in. OPEN IN NEW TAB stays under a page all the time: a
  // site that refuses to be framed shows blank, and the page cannot tell.
  //   While it is up the game gets no key presses (releases still reach it, so nothing stays held)
  // and no mouse; Esc or CLOSE end it, and the game has the keyboard and the mouse back.
  function motdOverlay() {
    const MAX_SIDE = 2048;
    // localhost's family and the usual names of private networks: no splash comes from them
    const PRIVATE = [".localhost", ".local", ".localdomain", ".lan", ".home", ".internal", ".intranet", ".corp", ".home.arpa", ".private"];
    let box = null, pending = null;

    function address(raw, picture) {
      const text = String(raw || "");
      let u;
      if (!text || text.length > 255) return null;
      try {
        u = new URL(text);
      } catch (e) {
        return null;
      }
      const host = u.hostname.toLowerCase();
      if (u.protocol !== "https:" || u.username || u.password) return null;
      if (!/^[a-z0-9.-]+$/.test(host) || !/[a-z]/.test(host) || !host.includes(".") || host.startsWith(".") || host.endsWith(".")) return null;
      if (PRIVATE.some((tail) => host.endsWith(tail))) return null;
      const own = location.hostname.toLowerCase();
      if ((host === own || host.endsWith("." + own)) && !u.pathname.startsWith("/motd/")) return null;
      if (picture && u.hash) return null;
      return u;
    }

    // the engine's h9_motd_result; the module is up by the time a server is joined
    function answer(shown, tries) {
      if (stopped) return;
      if (!mod) {
        if ((tries || 0) < 25) setTimeout(() => answer(shown, (tries || 0) + 1), 200);
        return;
      }
      command("h9_motd_result " + (shown ? 1 : 0));
    }

    function el(tag, cls, text) {
      const e = document.createElement(tag);
      if (cls) e.className = cls;
      if (text) e.textContent = text;
      return e;
    }

    function button(label, cls, onClick) {
      const b = el("button", "btn " + cls, label);
      b.type = "button";
      b.addEventListener("click", onClick);
      return b;
    }

    // the player closes it: the game has the keyboard back
    function close() {
      hide();
      $("canvas").focus();
    }

    function hide() {
      if (pending) {
        pending.onload = pending.onerror = null;
        pending.src = "";
        pending = null;
      }
      if (box) {
        const had = box.contains(document.activeElement);
        box.remove();
        box = null;
        if (had) $("canvas").focus();
      }
    }

    // OPEN PAGE: the whole address and its site first, then a link the player clicks
    function confirmRow(foot, url) {
      const row = el("div", "motd-confirm");
      row.appendChild(el("p", "", "Open this address in a new tab?"));
      row.appendChild(el("p", "motd-site", "Site: " + url.hostname));
      row.appendChild(el("p", "motd-url", url.href));
      const go = el("a", "btn btn-primary", "Open in new tab");
      go.href = url.href;
      go.target = "_blank";
      go.rel = "noopener noreferrer";
      go.referrerPolicy = "no-referrer";
      go.addEventListener("click", () => setTimeout(() => row.replaceWith(foot), 0));
      const actions = el("div", "motd-actions");
      actions.appendChild(go);
      actions.appendChild(button("Cancel", "btn-ghost", () => row.replaceWith(foot)));
      row.appendChild(actions);
      foot.replaceWith(row);
      go.focus();
    }

    function show(m) {
      hide();
      // a friend's own game: a picture or page from an address of the host's choice would tell the host this player's IP address.
      // The engine shows the text MOTD
      if (friend.here()) {
        note("page: no splash MOTD in a friend's game");
        return false;
      }
      const isPage = !!m && m.type === "page";
      const page = m && m.page ? address(m.page, false) : null;
      const pic = !isPage && m && m.image ? address(m.image, true) : null;
      if (isPage ? !page : !pic) {
        note("page: splash MOTD refused: its address is not one this page shows");
        return false;
      }

      const shown = el("div", "motd");
      shown.setAttribute("role", "dialog");
      shown.setAttribute("aria-modal", "true");
      shown.setAttribute("aria-label", "Message of the day");
      const panel = el("div", "motd-panel");
      const head = el("div", "motd-head");
      const titles = el("div", "motd-titles");
      titles.appendChild(el("div", "motd-title", String(m.title || "") || "Message of the day"));
      titles.appendChild(el("div", "motd-source", isPage ? "Web page at " + page.hostname : "Picture from " + pic.hostname));
      head.appendChild(titles);
      head.appendChild(button("Close (esc)", "btn-ghost", close));
      const body = el("div", "motd-body");
      const foot = el("div", "motd-actions");
      if (page) foot.appendChild(button((isPage ? "OPEN IN NEW TAB (" : "OPEN PAGE (") + page.hostname + ")", "btn-ghost", () => confirmRow(foot, page)));
      panel.appendChild(head);
      panel.appendChild(body);
      if (page) panel.appendChild(foot);
      shown.appendChild(panel);
      box = shown;

      const put = () => {
        $("stage").appendChild(shown);
        if (document.exitPointerLock) document.exitPointerLock();
        const first = head.querySelector("button");
        if (first) first.focus();
      };

      if (isPage) {
        const frame = document.createElement("iframe");
        frame.setAttribute("sandbox", "allow-scripts allow-forms allow-popups allow-popups-to-escape-sandbox");
        frame.setAttribute("allow", "camera 'none'; microphone 'none'; geolocation 'none'; fullscreen 'none'; payment 'none'; usb 'none'; display-capture 'none'; clipboard-read 'none'");
        frame.setAttribute("credentialless", "");
        frame.referrerPolicy = "no-referrer";
        frame.title = "Page from " + page.hostname;
        frame.src = page.href;
        body.appendChild(frame);
        put();
        setTimeout(() => answer(true), 0);
        return true;
      }

      // the picture is shown once it is here and its size is known; until then the game plays on
      const img = new Image();
      pending = img;
      img.decoding = "async";
      img.referrerPolicy = "no-referrer";
      img.alt = "Message of the day from " + pic.hostname;
      img.onload = () => {
        if (box !== shown) return;
        pending = null;
        if (!img.naturalWidth || !img.naturalHeight || img.naturalWidth > MAX_SIDE || img.naturalHeight > MAX_SIDE) {
          note("page: splash picture refused: " + img.naturalWidth + " x " + img.naturalHeight + ", over " + MAX_SIDE + " a side");
          hide();
          answer(false);
          return;
        }
        body.appendChild(img);
        put();
        answer(true);
      };
      img.onerror = () => {
        if (box !== shown) return;
        pending = null;
        note("page: splash picture could not be loaded from " + pic.hostname);
        hide();
        answer(false);
      };
      img.src = pic.href;
      return true;
    }

    // Key presses go to the splash, not the game, while it is on screen: the engine listens on the
    // window, so this listener (made before the engine starts) stops them at the window first.
    // Releases pass, so a key held as it came up is let go in the game.
    const keys = (e) => {
      if (!box || !box.isConnected) return;
      if (e.type === "keydown" && e.key === "Escape") {
        e.preventDefault();
        close();
      }
      e.stopImmediatePropagation();
    };
    window.addEventListener("keydown", keys, true);
    window.addEventListener("keypress", keys, true);

    return { show, hide };
  }

  // The engine draws, and with that talks to the server, once per animation frame, and a hidden
  // tab gets none: the server would drop the player. While the tab is hidden, a worker's clock
  // runs the waiting frames ten times a second.
  function keepFramesInHiddenTab() {
    const raf = window.requestAnimationFrame.bind(window);
    const caf = window.cancelAnimationFrame.bind(window);
    const waiting = new Map();
    let seq = 0;
    window.requestAnimationFrame = (cb) => {
      const id = ++seq;
      waiting.set(id, { cb, real: raf((t) => { if (waiting.delete(id)) cb(t); }) });
      return id;
    };
    window.cancelAnimationFrame = (id) => {
      const w = waiting.get(id);
      if (w) {
        waiting.delete(id);
        caf(w.real);
      }
    };
    try {
      const src = "setInterval(function () { postMessage(0); }, 100);";
      const clock = new Worker(URL.createObjectURL(new Blob([src], { type: "text/javascript" })));
      clock.onmessage = () => {
        if (!document.hidden) return;
        const now = performance.now();
        for (const [id, w] of Array.from(waiting)) {
          waiting.delete(id);
          caf(w.real);
          w.cb(now);
        }
      };
    } catch (e) { /* no worker: the game pauses while its tab is hidden */ }
  }

  function wsUrl(path) {
    const u = new URL(path, location.href);
    if (u.protocol === "https:") u.protocol = "wss:";
    else if (u.protocol === "http:") u.protocol = "ws:";
    return u.href;
  }

  // The engine's sockets (engine/platform/emscripten/net_emscripten.js calls these through
  // Module.net). Each socket is one WebSocket to the relay, opened on its first datagram; a closed
  // one is opened again on the next, and the relay then sends from a new port. Every message is one
  // datagram: 4 bytes of IPv4 address and 2 of port in network order, then the payload, the
  // destination on the way out and the source on the way in. The engine puts heap() and setErrno()
  // on this object when it makes its first socket.
  function relayNet(relayPath) {
    const AF_INET = 2, SOCK_DGRAM = 2;
    const EAGAIN = 6, EAFNOSUPPORT = 5; // Emscripten's errno numbers; EAGAIN is "no packet yet"
    const relay = wsUrl(relayPath || "relay");
    const sockets = new Map();
    const stats = { sent: 0, received: 0, dropped: 0 };
    let nextFd = 100, relayTold = false;

    const net = {
      stats,
      socket(family, type) {
        if (family !== AF_INET || (type & 15) !== SOCK_DGRAM) return fail(EAFNOSUPPORT);
        sockets.set(nextFd, { ws: null, pending: [], inbox: [], closed: false, retryAt: 0, backoff: 0 });
        return nextFd++;
      },
      bind: () => 0,
      closesocket(fd) {
        const sock = sockets.get(fd);
        if (sock) {
          sock.closed = true;
          try { if (sock.ws) sock.ws.close(); } catch (e) { /* already closed */ }
        }
        sockets.delete(fd);
        return 0;
      },
      sendto(fd, buf, len, flags, addr) {
        const sock = sockets.get(fd), h = net.heap();
        if (!sock || !addr || (h[addr] | (h[addr + 1] << 8)) !== AF_INET) return len;
        // a broadcast is the LAN tab's discovery, which a relay cannot carry
        if (h[addr + 4] === 255 && h[addr + 5] === 255 && h[addr + 6] === 255 && h[addr + 7] === 255) {
          stats.dropped++;
          return len;
        }
        const frame = new Uint8Array(6 + len);
        frame.set(h.subarray(addr + 4, addr + 8), 0);
        frame[4] = h[addr + 2];
        frame[5] = h[addr + 3];
        frame.set(h.subarray(buf, buf + len), 6);
        if (friend.takes(sock, frame)) {
          stats.sent++;
          return len;
        }
        const ws = link(sock);
        if (ws && ws.readyState === WebSocket.OPEN) {
          ws.send(frame);
          stats.sent++;
        } else if (ws && ws.readyState === WebSocket.CONNECTING && sock.pending.length < 256) {
          sock.pending.push(frame);
        } else {
          stats.dropped++;
        }
        return len;
      },
      recvfrom(fd, buf, len, flags, addr, addrlen) {
        const sock = sockets.get(fd);
        const p = sock && sock.inbox.shift();
        if (!p) return fail(EAGAIN);
        const h = net.heap(), n = Math.min(len, p.length - 6);
        h.set(p.subarray(6, 6 + n), buf);
        if (addr) {
          h.fill(0, addr, addr + 16);
          h[addr] = AF_INET;
          h[addr + 2] = p[4];
          h[addr + 3] = p[5];
          h.set(p.subarray(0, 4), addr + 4);
          if (addrlen) h.set([16, 0, 0, 0], addrlen);
        }
        stats.received++;
        return n;
      },
      select: () => 0,
      connect: () => fail(EAFNOSUPPORT),
      send: () => fail(EAFNOSUPPORT),
      recv: () => fail(EAGAIN),
      getsockname: () => -1,
      gethostname: () => -1,
      gethostbyname: () => 0,
      getaddrinfo: () => -1, // names are not resolved here: servers are given as ip:port
    };

    function fail(code) {
      if (net.setErrno) net.setErrno(code);
      return -1;
    }

    // A WebSocket the relay refused (it answers the upgrade with an HTTP status, which the page
    // only sees as a close before any open) or closed for sending too much is asked for again
    // after a pause: 3 s, then twice as long each time up to 30 s, so the engine's datagrams in
    // between do not make a storm of upgrades. An idle close is not a refusal: the next datagram
    // opens a new one at once. The datagrams of a pause are dropped; the engine sends again.
    function link(sock) {
      if (sock.ws && (sock.ws.readyState === WebSocket.CONNECTING || sock.ws.readyState === WebSocket.OPEN)) return sock.ws;
      if (performance.now() < sock.retryAt) return null;
      let ws, opened = false;
      try {
        ws = new WebSocket(relay + (net.proves ? "?proof=1" : "")); // the engine says so (cl_idproof.c)
      } catch (e) {
        note("net: no relay: " + e.message);
        return null;
      }
      ws.binaryType = "arraybuffer";
      sock.ws = ws;
      sock.pending = [];
      ws.onopen = () => {
        opened = true;
        sock.backoff = 0;
        for (const frame of sock.pending) ws.send(frame);
        stats.sent += sock.pending.length;
        sock.pending = [];
        note("net: relay open");
        if (relayTold) {
          relayTold = false;
          status("");
        }
      };
      ws.onmessage = (e) => {
        if (!(e.data instanceof ArrayBuffer) || e.data.byteLength < 6) return;
        if (sock.inbox.length < 1024) sock.inbox.push(new Uint8Array(e.data));
        else stats.dropped++;
      };
      ws.onclose = (e) => {
        if (sock.ws === ws) sock.ws = null;
        if (sock.closed) return;
        note("net: relay closed, code " + e.code + (e.reason ? ": " + e.reason : "") + (opened ? "" : ", before it opened"));
        // the relay's close codes: 4401 the session ended, 4403 the account is suspended
        if (e.code === 4401 || e.code === 4403) {
          sock.retryAt = performance.now() + 30000;
          relayTold = true;
          status(e.code === 4403 ? "This account is suspended: the game cannot reach the servers."
            : "Signed out: sign in again in another tab, and the game reaches the servers again.");
          return;
        }
        if (!opened || e.code === 4429 || e.code === 1011 || e.code === 1001) {
          sock.backoff = Math.min(30000, sock.backoff ? sock.backoff * 2 : 3000);
          sock.retryAt = performance.now() + sock.backoff;
        }
      };
      return ws;
    }

    return net;
  }

  // The two buttons lie over the game's lower right corner, where the weapon in hand is named. They fade while the game
  // has the mouse, and are back with it: Esc, a menu, the character screen.
  document.addEventListener("pointerlockchange", () => {
    $("stage").classList.toggle("mouse-held", document.pointerLockElement === $("canvas"));
  });

  $("stageFull").addEventListener("click", () => {
    const stage = $("stage");
    if (stage.requestFullscreen) stage.requestFullscreen().catch(() => {});
    $("canvas").focus();
  });

  // Tab is the scoreboard in game. SDL keeps the browser from using it when a press reaches SDL; this makes
  // sure of it for every press while the game runs, a held one and the cursor's clicks on the board included:
  // the browser's focus never walks off the game onto the page's buttons.
  window.addEventListener("keydown", (e) => {
    if (e.key === "Tab" && started && !stopped && !e.ctrlKey && !e.altKey && !e.metaKey) e.preventDefault();
  }, true);

  // Esc opens the game's menu, and Ctrl+W is crouch and forward. In full screen, Chrome and Edge
  // hand such keys to the page when it asks; out of it the browser keeps them.
  document.addEventListener("fullscreenchange", () => {
    const kb = navigator.keyboard;
    if (!kb || !kb.lock) return;
    if (document.fullscreenElement) kb.lock(["Escape", "KeyW", "KeyT", "KeyN"]).catch(() => {});
    else kb.unlock();
  });

  // Leaving the page drops the player from the game server at once: the engine's own disconnect goes out over the
  // relay before the page goes, where the server would otherwise hold a frozen player until sv_timeout ran out.
  // A connection that is simply lost cannot say goodbye; the server times that player out.
  let saidGoodbye = false;
  function disconnectNow() {
    if (!mod || stopped || gone || saidGoodbye) return;
    saidGoodbye = true;
    try { mod.ccall("Cmd_ExecuteString", null, ["string"], ["disconnect"]); } catch (e) { /* the server times the player out instead */ }
  }

  $("stageLeave").addEventListener("click", () => {
    if (mod && !stopped && !gone) {
      try { mod.ccall("Cmd_ExecuteString", null, ["string"], ["host_writeconfig"]); } catch (e) { /* the copy from the last save stands */ }
    }
    disconnectNow();
    // a moment for the disconnect to leave through the relay before the page goes
    setTimeout(goHome, 200);
  });

  window.addEventListener("beforeunload", (e) => {
    if (!started || stopped || leaving) return;
    saveConfig(false);
    e.preventDefault();
    e.returnValue = "";
  });
  window.addEventListener("pagehide", () => {
    disconnectNow();
    saveConfig(false);
  });

  // An error in the game's own code ends its main loop: say so instead of leaving a frozen picture.
  window.addEventListener("error", (e) => {
    if (!started || stopped) return;
    const msg = String(e.message || "");
    if ((typeof WebAssembly === "object" && e.error instanceof WebAssembly.RuntimeError) || /RuntimeError|unreachable|out of bounds/.test(msg)) {
      stop("The game stopped: " + msg + ".");
    }
  });

  init();
})();
