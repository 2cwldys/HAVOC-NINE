// HAVOC9 account pages: CREATE ACCOUNT (account/signup/), SIGN IN (account/login/) and the
// account page (account/). Each page has one of the forms below; this script runs whichever it
// finds. It talks to the account service on this site (/api/), sends JSON, and shows the
// service's own messages. Nothing typed here is kept in the browser.
(() => {
  "use strict";

  const script = document.currentScript;
  const root = new URL("../", script && script.src ? script.src : location.href);
  const api = (p) => new URL("api/" + p, root).href;
  const $ = (id) => document.getElementById(id);
  const OFFLINE = "The account service is not answering. Try again in a minute.";

  async function call(method, path, body) {
    const headers = { Accept: "application/json" };
    if (body) headers["Content-Type"] = "application/json";
    const r = await fetch(api(path), { method, headers, body: body ? JSON.stringify(body) : undefined, credentials: "same-origin", cache: "no-store" });
    let data = {};
    try { data = await r.json(); } catch (e) { /* no JSON body */ }
    return { status: r.status, data: data || {} };
  }

  function message(res) {
    if (res.data && typeof res.data.message === "string") return res.data.message;
    if (res.status >= 500) return OFFLINE;
    return "Something went wrong (" + res.status + "). Try again.";
  }

  function say(el, text) {
    el.textContent = text;
    return false;
  }

  function busy(form, on) {
    for (const b of form.querySelectorAll("button")) b.disabled = on;
  }

  // Where to go after signing in: ?next= when it is a plain path inside this site (with a plain
  // query, such as forum/thread/?t=12&page=2), else the account page.
  function nextUrl() {
    const n = new URLSearchParams(location.search).get("next") || "";
    const plain = /^[A-Za-z0-9][A-Za-z0-9_./-]{0,199}(\?[A-Za-z0-9_.=&%-]{1,200})?$/.test(n) && !n.includes("..") && !n.includes("//");
    const target = new URL(plain ? n : "account/", root);
    return target.origin === location.origin ? target.href : new URL("account/", root).href;
  }

  function keepNext() {
    const n = new URLSearchParams(location.search).get("next");
    if (!n) return;
    for (const a of document.querySelectorAll("a[data-keep-next]")) {
      const u = new URL(a.href);
      u.searchParams.set("next", n);
      a.href = u.href;
    }
  }

  function day(iso, withTime) {
    if (!iso) return "-";
    const d = new Date(iso);
    return withTime
      ? d.toLocaleString(undefined, { year: "numeric", month: "long", day: "numeric", hour: "2-digit", minute: "2-digit" })
      : d.toLocaleDateString(undefined, { year: "numeric", month: "long", day: "numeric" });
  }

  // Sign-up has two steps: name and password, then the terms (the article of terms/index.html, the one copy of them). Nothing is
  // sent before "I agree", and that can be pressed once the reader has been at the text's end. "I do not agree", and the browser's
  // Back, make nothing, empty the form and start over.
  const signupForm = $("signupForm");
  if (signupForm) {
    keepNext();
    const err = $("formError"), note = $("signupNote"), step = $("termsStep"), box = $("termsRead"), yes = $("termsYes"), no = $("termsNo");
    const DECLINED = "No account was made: a HAVOC 9 account needs your agreement to the terms of service.";
    const NEAR = 8; // pixels: zoomed in, a box may never reach its last one
    let version = 0, seen = false, entry = false, sending = false; // the text shown, whether its end was; our own entry in the browser's history

    async function load() {
      const url = new URL("terms/index.html", root);
      try {
        // not the page itself: Cloudflare's human check stands before it, and may be due again by now
        const r = await fetch(new URL("api/terms", root).href, { cache: "no-cache" });
        const text = r.ok ? new DOMParser().parseFromString((await r.json()).html, "text/html").getElementById("terms") : null;
        if (!text) return false;
        if (Number(text.dataset.version) !== version) seen = false;
        version = Number(text.dataset.version);
        const own = document.importNode(text, true);
        for (const a of own.querySelectorAll("a[href]")) { // in a tab of their own: this one holds what was typed
          a.href = new URL(a.getAttribute("href"), url).href;
          a.target = "_blank";
          a.rel = "noopener";
        }
        const end = document.createElement("p");
        end.className = "terms-end";
        end.tabIndex = 0; // the Tab key and a screen reader get to the end by it, and the box scrolls along
        end.textContent = "End of the terms of service";
        box.replaceChildren(own, end);
        return true;
      } catch (x) {
        return false;
      }
    }

    function look() {
      if (step.hidden || sending) return;
      if (!seen && box.clientHeight > 0 && box.scrollTop + box.clientHeight >= box.scrollHeight - NEAR) seen = true;
      if (seen !== yes.disabled && $("termsSay").textContent) return;
      yes.disabled = !seen;
      say($("termsSay"), seen ? "You have reached the end. You can agree now." : "Scroll to the end to agree");
    }

    function show(terms) {
      step.hidden = !terms;
      $("signupBox").hidden = terms;
      if (terms) step.scrollIntoView({ block: "start", behavior: "instant" });
      else window.scrollTo({ top: 0, behavior: "instant" });
    }

    // back to the form; the entry the step put in the history goes too
    function leave() {
      show(false);
      if (entry) {
        entry = false;
        history.back();
      }
    }

    function decline() {
      leave();
      signupForm.reset();
      seen = false;
      say(err, "");
      note.hidden = false;
      say(note, DECLINED);
      signupForm.elements.username.focus({ preventScroll: true });
    }

    async function send(terms) {
      const username = signupForm.elements.username.value.trim(), password = signupForm.elements.password.value;
      try {
        const res = await call("POST", "signup", { username, password, terms });
        if (res.status === 201) {
          location.href = nextUrl();
          return true;
        }
        if (res.data.error === "old_terms") version = 0;
        say(err, message(res));
      } catch (x) {
        say(err, OFFLINE);
      }
      return false;
    }

    signupForm.addEventListener("submit", async (e) => {
      e.preventDefault();
      say(err, "");
      if (note) note.hidden = true;
      const username = signupForm.elements.username.value.trim();
      const password = signupForm.elements.password.value;
      if (username.length < 3 || username.length > 20) return say(err, "Use 3 to 20 characters for the username.");
      if (Array.from(password).length < 10) return say(err, "Use at least 10 characters for the password.");
      if (password !== signupForm.elements.password2.value) return say(err, "The two passwords are not the same.");
      busy(signupForm, true);
      try {
        // the browser's old copy of this page has no second step: the service's answer says what to do
        if (!step) return await send(null);
        if (!(await load())) return say(err, "The terms of service could not be loaded. Try again in a minute.");
      } finally {
        busy(signupForm, false);
      }
      say($("termsSay"), "");
      show(true);
      box.scrollTop = 0;
      box.focus({ preventScroll: true });
      history.pushState({ h9terms: 1 }, "");
      entry = true;
      look();
    });

    if (step) {
      box.addEventListener("scroll", look, { passive: true });
      if (window.ResizeObserver) new ResizeObserver(look).observe(box);
      no.addEventListener("click", decline);
      yes.addEventListener("click", async () => {
        if (!seen || sending) return;
        sending = yes.disabled = no.disabled = true;
        const made = await send(version);
        sending = no.disabled = false;
        if (made) return;
        yes.disabled = !seen;
        leave();
        signupForm.elements.username.focus({ preventScroll: true });
        err.scrollIntoView({ block: "center" });
      });
      window.addEventListener("popstate", () => {
        if (!entry) return;
        entry = false;
        if (!step.hidden && !sending) decline();
      });
    }
  }

  const loginForm = $("loginForm");
  if (loginForm) {
    keepNext();
    loginForm.addEventListener("submit", async (e) => {
      e.preventDefault();
      const err = $("formError");
      err.textContent = "";
      const username = loginForm.elements.username.value.trim();
      const password = loginForm.elements.password.value;
      if (!username || !password) return say(err, "Type your username and your password.");
      busy(loginForm, true);
      try {
        const res = await call("POST", "login", { username, password });
        if (res.status === 200) {
          location.href = nextUrl();
          return;
        }
        if (res.status === 403 && res.data.error === "account_suspended") {
          let text = "This account is suspended" + (res.data.until ? " until " + day(res.data.until, true) : "") + ".";
          if (res.data.reason) text += " Reason: " + res.data.reason;
          say(err, text);
        } else {
          say(err, message(res));
        }
      } catch (x) {
        say(err, OFFLINE);
      } finally {
        busy(loginForm, false);
      }
    });
  }

  if ($("signedIn")) {
    const show = (id) => {
      for (const s of ["accountLoading", "accountUnavailable", "signedOut", "signedIn"]) $(s).hidden = s !== id;
    };

    const roles = { user: "Player", moderator: "Moderator", admin: "Admin" };

    // the PLAYER ID row's own text: the start of the id
    let shortPlayerId = "";

    function fill(a) {
      $("fUsername").textContent = a.username;
      $("fRole").textContent = roles[a.role] || a.role;
      $("fCreated").textContent = day(a.created);
      $("fLastLogin").textContent = day(a.lastLogin, true);
      shortPlayerId = a.playerIdShort + "...";
      $("fPlayerId").textContent = shortPlayerId;
      $("playerIdShow").textContent = "Show";
      $("fSessions").textContent = a.sessions + (a.sessions === 1 ? " browser" : " browsers");
      $("pwUsername").value = a.username;
      const box = $("serverIds");
      box.textContent = "";
      if (!a.servers || !a.servers.length) {
        const p = document.createElement("p");
        p.className = "account-small";
        p.style.padding = "1rem";
        p.textContent = "No H9 servers are on the list yet.";
        box.appendChild(p);
      }
      for (const s of a.servers || []) {
        const row = document.createElement("div");
        row.className = "feature-row";
        const label = document.createElement("span");
        label.className = "feature-label";
        label.textContent = s.name;
        label.title = s.address;
        const value = document.createElement("span");
        value.className = "feature-value";
        const code = document.createElement("code");
        code.textContent = s.clientId;
        value.appendChild(code);
        row.append(label, value);
        box.appendChild(row);
      }
    }

    // ---- the whole player id, in the PLAYER ID row: fetched (GET /api/player) on SHOW or COPY
    // only, and kept nowhere; SHOW puts it in the row until HIDE or the page is left ----
    async function fullPlayerId() {
      $("playerIdError").textContent = "";
      const res = await call("GET", "player").catch(() => null);
      const id = res && res.status === 200 ? String(res.data.playerId || "") : "";
      if (/^[0-9a-f]{32}$/.test(id)) return id;
      say($("playerIdError"), res ? message(res) : OFFLINE);
      return null;
    }

    $("playerIdShow").addEventListener("click", async () => {
      if ($("playerIdShow").textContent === "Hide") {
        $("fPlayerId").textContent = shortPlayerId;
        $("playerIdShow").textContent = "Show";
        return;
      }
      const id = await fullPlayerId();
      if (!id) return;
      $("fPlayerId").textContent = id;
      $("playerIdShow").textContent = "Hide";
    });

    $("playerIdCopy").addEventListener("click", async () => {
      const id = await fullPlayerId();
      if (!id) return;
      const done = $("playerIdDone");
      try {
        await navigator.clipboard.writeText(id);
        done.textContent = "Copied. Paste it into enter_userid.cmd.";
      } catch (e) {
        done.textContent = "Copying is blocked here: press SHOW and copy it by hand.";
      }
      done.hidden = false;
    });

    // ---- Discord: linked once, for the registered role (h9web's discord module; hidden without it) ----
    const DISCORD_SAID = {
      linked: "Your Discord account is linked, and the registered role is yours.",
      pending: "Your Discord account is linked. Join H9's Discord and the registered role follows within a quarter of an hour.",
      taken: "That Discord account is linked to another HAVOC 9 account already. If it is yours, ask an admin on Discord.",
      already: "This account is linked to a Discord account already.",
      restart: "That sign-in with Discord ran out, was used already, or did not start in this browser. Nothing was linked: start again here with SYNC YOUR DISCORD.",
      cancelled: "Discord did not share your account, so nothing was linked.",
      off: "Discord linking is switched off just now.",
      error: "Discord did not answer as expected. Try again in a minute.",
    };

    async function loadDiscord() {
      let res = null;
      try { res = await call("GET", "discord/status"); } catch (e) { /* offline */ }
      if (!res || res.status !== 200 || !res.data.enabled) return;
      $("discord").hidden = false;
      const link = res.data.link;
      const said = DISCORD_SAID[new URLSearchParams(location.search).get("discord")];
      const lines = said ? [said] : [];
      if (link) {
        lines.push("Linked to " + link.displayName + " since " + day(link.linked) + ". "
          + ({ granted: "You have the registered role.", pending: "The registered role comes once you join H9's Discord.", withheld: "The registered role is held back while this account is suspended." }[link.role] || ""));
        lines.push("Only an admin can free the link, for a player who has lost that Discord account.");
      }
      $("discordState").textContent = lines.join(" ");
      $("discordState").hidden = !lines.length;
      $("discordSync").hidden = !!link;
      const invite = String(res.data.inviteUrl || "");
      if (/^https:\/\/(discord\.gg|discord\.com)\//.test(invite) && (!link || link.role === "pending")) {
        $("discordInvite").href = invite;
        $("discordInvite").hidden = false;
      }
    }

    // ---- linked games (h9web's lib/link.js): the games that play as this account, each with REVOKE ----
    async function loadLinked() {
      const box = $("linkedList");
      let res = null;
      try { res = await call("GET", "link/devices"); } catch (e) { /* offline */ }
      box.textContent = "";
      const note = (text) => {
        const p = document.createElement("p");
        p.className = "account-small";
        p.style.padding = "1rem";
        p.textContent = text;
        box.appendChild(p);
      };
      if (!res || res.status !== 200) return note(res ? message(res) : OFFLINE);
      const games = res.data.devices || [];
      if (!games.length) return note("No game is linked to this account yet.");
      for (const g of games) {
        const row = document.createElement("div");
        row.className = "feature-row";
        const label = document.createElement("span");
        label.className = "feature-label";
        label.textContent = g.label;
        const value = document.createElement("span");
        value.className = "feature-value";
        value.append("Linked " + day(g.linked) + ", last checked in " + day(g.lastSeen, true) + (g.device ? ". Device " : "."));
        if (g.device) {
          const code = document.createElement("code");
          code.textContent = g.device;
          value.append(code);
        }
        const revoke = document.createElement("button");
        revoke.type = "button";
        revoke.className = "account-mini";
        revoke.textContent = "Revoke";
        revoke.addEventListener("click", async () => {
          $("linkedError").textContent = "";
          if (!window.confirm("Revoke " + g.label + ", linked " + day(g.linked) + "? It finds out the next time it starts, and gets an id of its own again.")) return;
          revoke.disabled = true;
          const r = await call("POST", "link/devices/" + g.id + "/revoke", {}).catch(() => null);
          if (r && r.status === 200) loadLinked();
          else {
            revoke.disabled = false;
            say($("linkedError"), r ? message(r) : OFFLINE);
          }
        });
        value.append(" ", revoke);
        row.append(label, value);
        box.appendChild(row);
      }
    }

    $("discordSync").addEventListener("click", async () => {
      $("discordError").textContent = "";
      const res = await call("POST", "discord/sync", {}).catch(() => null);
      if (res && res.status === 200 && /^https?:\/\//.test(String(res.data.url || ""))) {
        window.top.location.href = res.data.url; // another site: never inside the music's frame
        return;
      }
      say($("discordError"), res ? message(res) : OFFLINE);
    });

    // ---- the profile picture: the forum's (the section stays hidden without the forum module) ----
    const PICTURE_TYPES = ["image/png", "image/jpeg", "image/webp", "image/gif"];
    const mb = (n) => (n / 1048576).toFixed(n % 1048576 ? 1 : 0) + " MB";
    let pictureLimits = null;

    async function loadPicture() {
      let res = null;
      try { res = await call("GET", "forum/avatar"); } catch (e) { /* offline */ }
      if (!res || res.status !== 200) return;
      const p = res.data.picture;
      pictureLimits = res.data.limits;
      $("pictureSection").hidden = false;
      $("pictureImg").src = p ? new URL("api/forum/avatars/" + p.id + "?v=" + p.v, root).href : new URL("assets/avatar-default.png", root).href;
      $("pictureInfo").textContent = p
        ? p.type.replace("image/", "").toUpperCase() + ", " + p.width + " x " + p.height + (p.frames > 1 ? ", " + p.frames + " frames" : "") + ", " + Math.max(1, Math.round(p.bytes / 1024)) + " KB"
        : "No picture yet: the forum shows the default one.";
      $("pictureRemove").hidden = !p;
      $("pictureRules").textContent = "Up to " + mb(pictureLimits.maxBytes) + " and " + pictureLimits.maxSide + " x " + pictureLimits.maxSide
        + "; a GIF or WebP may move (" + pictureLimits.maxFrames + " frames at most). It shows beside your forum posts, on your forum profile and, its middle square, on the in-game scoreboard. The camera, the place and the other details a file carries are removed before it is kept.";
      if (!pictureLimits.enabled) {
        $("pictureRules").textContent = "Profile pictures are switched off on this site for now.";
        busy($("pictureForm"), true);
      }
      gameCopy(p);
    }

    // The scoreboard's copy of a JPEG or WebP picture (the site decodes PNG and GIF itself): this
    // browser draws the picture the forum keeps, takes its middle square at 64 x 64 and sends it as a
    // PNG (POST /api/presence/avatar). Right after an upload, and on a later visit for a picture whose
    // copy is still missing. Until it comes, the scoreboard shows the site's default picture.
    async function gameCopy(p) {
      if (!p || (p.type !== "image/jpeg" && p.type !== "image/webp") || typeof createImageBitmap !== "function") return;
      let st = null;
      try { st = await call("GET", "presence/avatar"); } catch (e) { /* offline */ }
      if (!st || st.status !== 200 || !st.data.needed || !st.data.picture || st.data.picture.v !== p.v) return;
      try {
        const r = await fetch(new URL("api/forum/avatars/" + p.id + "?v=" + p.v, root).href, { credentials: "same-origin", cache: "no-store" });
        if (!r.ok) return;
        const img = await createImageBitmap(await r.blob());
        const side = st.data.side || 64;
        let size = Math.min(img.width, img.height);
        let source = img;
        let sx = (img.width - size) / 2;
        let sy = (img.height - size) / 2;
        // halved in steps first, so the last step averages evenly
        while (size >= side * 2) {
          const half = Math.ceil(size / 2);
          const c = document.createElement("canvas");
          c.width = half;
          c.height = half;
          const g = c.getContext("2d");
          g.imageSmoothingQuality = "high";
          g.drawImage(source, sx, sy, size, size, 0, 0, half, half);
          source = c;
          sx = 0;
          sy = 0;
          size = half;
        }
        const out = document.createElement("canvas");
        out.width = side;
        out.height = side;
        const g = out.getContext("2d");
        g.imageSmoothingEnabled = size > side;
        g.imageSmoothingQuality = "high";
        g.drawImage(source, sx, sy, size, size, 0, 0, side, side);
        if (img.close) img.close();
        const blob = await new Promise((resolve) => out.toBlob(resolve, "image/png"));
        if (!blob) return;
        const bytes = new Uint8Array(await blob.arrayBuffer());
        let bin = "";
        for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
        const res = await call("POST", "presence/avatar", { v: p.v, png: btoa(bin) });
        if (res.status !== 200) say($("pictureError"), "The in-game copy: " + message(res));
      } catch (e) { /* the scoreboard keeps the default picture; the next visit tries again */ }
    }

    $("pictureForm").addEventListener("submit", async (e) => {
      e.preventDefault();
      const err = $("pictureError");
      err.textContent = "";
      const file = $("pictureFile").files && $("pictureFile").files[0];
      if (!file) return say(err, "Choose a picture first.");
      if (pictureLimits && file.size > pictureLimits.maxBytes) return say(err, "The picture is larger than " + mb(pictureLimits.maxBytes) + ".");
      busy($("pictureForm"), true);
      try {
        // the picture's own bytes, sent as the image type it is
        const r = await fetch(api("forum/avatar"), {
          method: "PUT", body: file, credentials: "same-origin", cache: "no-store",
          headers: { Accept: "application/json", "Content-Type": PICTURE_TYPES.includes(file.type) ? file.type : "image/png" },
        });
        let data = {};
        try { data = await r.json(); } catch (x) { /* a proxy's own page */ }
        if (r.status === 200) {
          $("pictureFile").value = "";
          await loadPicture();
        } else {
          say(err, r.status === 413 ? "The picture is too large." : message({ status: r.status, data: data || {} }));
        }
      } catch (x) {
        say(err, OFFLINE);
      } finally {
        busy($("pictureForm"), !(pictureLimits && pictureLimits.enabled));
      }
    });

    $("pictureRemove").addEventListener("click", async () => {
      const res = await call("DELETE", "forum/avatar").catch(() => null);
      if (res && res.status === 200) loadPicture();
      else say($("pictureError"), res ? message(res) : OFFLINE);
    });

    // ---- the forum signature (the section stays hidden without the forum module) ----
    // Its preview is the server's own reading of it (POST forum/signature/preview), drawn by the
    // forum's own code (forum/forum.js, window.H9Forum.signature), so it shows exactly as under
    // each post: pictures from the hosts the server allows only, with no Referer, no taller than
    // the forum's signatureImageHeight.
    let signatureLimits = null;
    function drawSignature(tree, box) {
      box.textContent = "";
      if (Array.isArray(tree) && tree.length && window.H9Forum) {
        box.append(window.H9Forum.signature(tree, signatureLimits ? signatureLimits.imageHeight : 0));
      }
      if (!box.childNodes.length) box.textContent = "No signature.";
    }

    async function loadSignature() {
      let res = null;
      try { res = await call("GET", "forum/signature"); } catch (e) { /* offline */ }
      if (!res || res.status !== 200) return;
      const d = res.data;
      signatureLimits = d.limits;
      $("signatureSection").hidden = false;
      $("signatureText").value = d.signature || "";
      $("signatureText").maxLength = d.limits.maxChars;
      $("signatureShow").checked = d.showSignatures !== false;
      $("signatureRules").textContent = "Up to " + d.limits.maxChars + " characters on " + d.limits.maxLines + " lines"
        + (d.limits.images ? ", with " + d.limits.images + " picture" + (d.limits.images === 1 ? "" : "s") + " at most " + d.limits.imageHeight + " px tall" : ", no pictures") + "."
        + (d.limits.plainText ? " Your account is new: for now your signature shows as plain text, without links or pictures." : "");
      const state = $("signatureState");
      state.hidden = !d.block;
      if (d.block) state.textContent = "A moderator has stopped this account from setting a signature" + (d.block.until ? " until " + day(d.block.until, true) : "") + ". Reason: " + d.block.reason;
      if (!d.limits.enabled) {
        $("signatureRules").textContent = "Signatures are switched off on this site for now.";
        busy($("signatureForm"), true);
      }
      drawSignature(d.content, $("signaturePreview"));
    }

    let previewTimer = null;
    let previewSeq = 0;
    $("signatureText").addEventListener("input", () => {
      $("signatureDone").hidden = true;
      clearTimeout(previewTimer);
      previewTimer = setTimeout(async () => {
        const seq = ++previewSeq;
        const res = await call("POST", "forum/signature/preview", { signature: $("signatureText").value }).catch(() => null);
        if (!res || seq !== previewSeq) return;
        if (res.status !== 200) return say($("signatureError"), message(res));
        $("signatureError").textContent = res.data.error || "";
        drawSignature(res.data.content, $("signaturePreview"));
      }, 500);
    });

    $("signatureForm").addEventListener("submit", async (e) => {
      e.preventDefault();
      $("signatureError").textContent = "";
      $("signatureDone").hidden = true;
      busy($("signatureForm"), true);
      try {
        const res = await call("PUT", "forum/signature", { signature: $("signatureText").value });
        if (res.status !== 200) return say($("signatureError"), message(res));
        $("signatureDone").hidden = false;
        drawSignature(res.data.content, $("signaturePreview"));
      } catch (x) {
        say($("signatureError"), OFFLINE);
      } finally {
        busy($("signatureForm"), false);
      }
    });

    $("signatureShow").addEventListener("change", async () => {
      const want = $("signatureShow").checked;
      const res = await call("PUT", "forum/signature", { showSignatures: want }).catch(() => null);
      if (!res || res.status !== 200) {
        $("signatureShow").checked = !want;
        say($("signatureError"), res ? message(res) : OFFLINE);
      }
    });

    // ---- a username change: asked for here, decided by an admin ----
    async function loadRename() {
      let res = null;
      try { res = await call("GET", "account/rename"); } catch (e) { /* offline */ }
      if (!res || res.status !== 200) return;
      $("renameSection").hidden = false;
      const r = res.data.request;
      const parts = [];
      if (r && r.status === "pending") parts.push("Waiting for an admin: " + r.from + " to " + r.to + ", asked " + day(r.created, true) + ".");
      if (r && r.status === "denied") parts.push("Your request for " + r.to + " was turned down" + (r.reason ? ": " + r.reason : ".") );
      if (r && r.status === "approved") parts.push("Your name changed from " + r.from + " to " + r.to + " on " + day(r.decided) + ".");
      if (res.data.cooldownUntil) parts.push("You can ask for another change after " + day(res.data.cooldownUntil) + ".");
      $("renameState").textContent = parts.join(" ");
      $("renameState").hidden = !parts.length;
      $("renameCancel").hidden = !(r && r.status === "pending");
    }

    $("renameForm").addEventListener("submit", async (e) => {
      e.preventDefault();
      const err = $("renameError");
      err.textContent = "";
      const username = $("renameName").value.trim();
      if (username.length < 3 || username.length > 20) return say(err, "Use 3 to 20 characters for the username.");
      busy($("renameForm"), true);
      try {
        const res = await call("POST", "account/rename", { username });
        if (res.status === 201) {
          $("renameName").value = "";
          await loadRename();
        } else {
          say(err, message(res));
        }
      } catch (x) {
        say(err, OFFLINE);
      } finally {
        busy($("renameForm"), false);
      }
    });

    $("renameCancel").addEventListener("click", async () => {
      const res = await call("DELETE", "account/rename").catch(() => null);
      if (res && res.status === 200) loadRename();
      else say($("renameError"), res ? message(res) : OFFLINE);
    });

    (async () => {
      let res = null;
      try { res = await call("GET", "account"); } catch (e) { /* offline */ }
      if (!res || res.status >= 500) return show("accountUnavailable");
      if (res.status !== 200) return show("signedOut");
      fill(res.data);
      show("signedIn");
      loadPicture();
      loadSignature();
      loadRename();
      loadDiscord();
      loadLinked();
    })();

    const pwForm = $("passwordForm");
    pwForm.addEventListener("submit", async (e) => {
      e.preventDefault();
      const err = $("formError");
      const done = $("formDone");
      err.textContent = "";
      done.hidden = true;
      const currentPassword = pwForm.elements.currentPassword.value;
      const newPassword = pwForm.elements.newPassword.value;
      if (!currentPassword) return say(err, "Type your current password.");
      if (Array.from(newPassword).length < 10) return say(err, "Use at least 10 characters for the new password.");
      if (newPassword !== pwForm.elements.newPassword2.value) return say(err, "The two new passwords are not the same.");
      busy(pwForm, true);
      try {
        const res = await call("POST", "password", { currentPassword, newPassword });
        if (res.status === 200) {
          pwForm.reset();
          done.hidden = false;
          const again = await call("GET", "account");
          if (again.status === 200) fill(again.data);
        } else if (res.status === 401) {
          show("signedOut");
        } else {
          say(err, message(res));
        }
      } catch (x) {
        say(err, OFFLINE);
      } finally {
        busy(pwForm, false);
      }
    });

    async function signOut(everywhere) {
      try {
        await call("POST", "logout", everywhere ? { everywhere: true } : null);
      } catch (e) { /* the cookie may stay; the next page load shows the state */ }
      location.href = root.href;
    }
    $("signOut").addEventListener("click", () => signOut(false));
    $("signOutAll").addEventListener("click", () => signOut(true));
  }
})();
