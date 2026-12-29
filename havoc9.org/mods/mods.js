// HAVOC9: the mods page: the list, one mod, my mods, adding and changing one, the terms and the takedown request. All of it comes from
// /api/mods/ (h9web's modules/mods); this page decides nothing. What people wrote is only ever set as text. Shown inside the game it can also
// ask the game to install (bridge.js).
//
// ./               the list          ./?m=12         one mod          ./?v=mine, add, terms, claim, staff (admins)      ./?v=edit&m=12
(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const params = new URLSearchParams(location.search);
  const game = window.h9mods;
  const OFFLINE = "The site is not answering. Try again in a minute.";
  const RISK = "Mods are made by other players. You download them from their author, at your own risk: none of the mod files are hosted on our machines, and we cannot certify that each one is safe. We honor takedown requests.";
  const LARGE = 1280, LARGE_BYTES = 600 * 1024, SMALL = 400, SMALL_BYTES = 250 * 1024;
  const root = $("modsView");
  let me = null, inGame = false, redraw = () => {};

  // The terms: the article of the terms page, the one copy of them, asked for when it is first shown. null: it did not come, and then
  // nobody is asked to say yes. The yes names the version of the text that was shown.
  // From /api/terms: Cloudflare's human check stands before the page itself, and the game's window cannot pass it.
  async function terms() {
    try {
      const r = await game.patient(new URL("../api/terms", location.href), { cache: "no-cache" });
      const text = r.ok ? new DOMParser().parseFromString((await r.json()).html, "text/html").getElementById("terms") : null;
      if (!text) return null;
      const form = text.querySelector("#termsForm");
      if (form) form.replaceChildren(el("a", { href: "./?v=claim" }, form.textContent));
      const own = document.importNode(text, true);
      own.className = "mods-terms";
      return own;
    } catch (e) {
      return null;
    }
  }
  const NO_TERMS = "The terms could not be loaded.";

  // ---- small things ----

  function el(tag, props, ...kids) {
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {})) {
      if (v === undefined || v === null || v === false) continue;
      if (k === "class") e.className = v;
      else if (k === "text") e.textContent = v;
      else if (k === "value") e.value = v;
      else if (k === "on") for (const [name, fn] of Object.entries(v)) e.addEventListener(name, fn);
      else e.setAttribute(k, v === true ? "" : String(v));
    }
    for (const kid of kids.flat()) if (kid !== null && kid !== undefined && kid !== false) e.append(kid instanceof Node ? kid : String(kid));
    return e;
  }
  async function call(method, path, body) {
    let r;
    try {
      r = await (method === "GET" ? game.patient : fetch)("/api/mods/" + path, {
        method, credentials: "same-origin", cache: "no-store",
        headers: { Accept: "application/json", ...(body === undefined ? {} : { "Content-Type": "application/json" }) }, body: body === undefined ? undefined : JSON.stringify(body),
      });
    } catch (e) {
      return { ok: false, status: 0, data: { message: OFFLINE } };
    }
    const data = (await r.json().catch(() => null)) || {};
    if (!r.ok && !data.message) data.message = r.status >= 500 ? OFFLINE : "Something went wrong (" + r.status + ").";
    return { ok: r.ok, status: r.status, data };
  }
  const size = (n) => (n < 1024 ? n + " bytes" : n < 1048576 ? Math.round(n / 1024) + " KB" : n < 1073741824 ? (n / 1048576).toFixed(n < 10485760 ? 1 : 0) + " MB" : (n / 1073741824).toFixed(1) + " GB");
  const day = (iso) => (iso ? new Date(iso).toLocaleDateString(undefined, { year: "numeric", month: "short", day: "numeric" }) : "");
  const many = (n, one, more = one + "s") => n.toLocaleString() + " " + (n === 1 ? one : more);
  const btn = (text, fn, kind = "btn-ghost") => el("button", { type: "button", class: "btn " + kind, on: { click: fn } }, text);
  const link = (text, href, cls) => el("a", { href, class: cls }, text);
  const show = (...kids) => { $("modsStatus").hidden = true; root.replaceChildren(...kids.flat().filter(Boolean)); };
  const stop = (message) => { root.replaceChildren(); $("modsStatus").hidden = false; $("modsStatus").textContent = message; };
  // the game's window has no key to load a page again
  const reload = () => btn("Try again", () => location.replace(location.pathname + location.search));
  const lost = (r) => { stop(r.data.message); if (!r.status || r.status >= 500) root.append(el("div", { class: "mods-do" }, reload())); };
  const title = (t) => { $("modsTitle").textContent = t; document.title = t + " \u00b7 HAVOC 9"; };
  let ids = 0;
  /** A label over its input, with a hint under it. */
  function field(label, input, hint) {
    input.id = input.id || "f" + ++ids;
    const h = hint && el("p", { class: "mods-hint", id: input.id + "h" }, hint);
    if (h) input.setAttribute("aria-describedby", h.id);
    return el("div", null, el("label", { class: "forum-label", for: input.id }, label), input, h);
  }
  const select = (options, value) => el("select", { class: "forum-select" }, Object.entries(options).map(([v, t]) => el("option", { value: v, selected: v === value }, t)));
  /** Runs an action behind a button: off while it runs, and its trouble said in out. */
  async function run(button, out, fn) {
    button.disabled = true;
    out.textContent = "";
    const r = await fn();
    button.disabled = false;
    if (!r.ok) out.textContent = r.data.message;
    return r;
  }

  // by the numbers: the letter of a patch (1.75b) is not one
  const older = (a, b) => {
    const x = a.split(".").map(parseFloat), y = b.split(".").map(parseFloat);
    for (let i = 0; i < 3; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) < (y[i] || 0);
    return false;
  };
  const letter = (v) => (/[a-z]$/.exec(v) || [""])[0];
  /** What to say about a mod and the player's version: { text, good } or null. The rule is h9web/modules/mods/rules.js', fits. */
  function fit(m, version) {
    if (!version) return null;
    if (!m.madeFor) return { text: "Its author does not say which version it is for", good: false };
    const same = !older(version, m.madeFor) && !older(m.madeFor, version);
    if (older(version, m.madeFor) || (same && letter(version) && letter(version) < letter(m.madeFor))) return { text: "Needs version " + m.madeFor + " of the game", good: false };
    if (same || (m.worksTo && !older(m.worksTo, version))) return { text: "Fits version " + version, good: true };
    return { text: "Not tried with " + version + " yet", good: false };
  }
  const fitLine = (f) => el("span", { class: "mods-fit" + (f.good ? "" : " is-not") }, f.text);

  // ---- before anything is shown ----

  async function gate() {
    title("Mods");
    const what = el("p", { class: "mods-say" }, "Maps, models, sounds and textures made by HAVOC 9 players. Install them in the game: main menu, Browse Content.");
    if (!me.open && !(me.account && me.account.early)) return show(what, el("p", null, "The mods page is not open yet."));
    const text = await terms();
    if (!me.account) {
      const next = "?next=" + encodeURIComponent("mods/" + (/^\?[A-Za-z0-9_.=&%-]+$/.test(location.search) ? location.search : ""));
      return show(el("div", { class: "mods-gate" }, what, el("p", null, "To see the list you need a havoc9.org account, and you say yes once to the terms below."), el("div", { class: "mods-do" },
        link("Sign in", "../account/login/" + next, "btn btn-primary"), link("Create an account", "../account/signup/" + next, "btn btn-ghost")), text || el("p", null, NO_TERMS)));
    }
    if (!text) return show(what, el("p", { class: "forum-error", role: "alert" }, NO_TERMS), el("div", { class: "mods-do" }, reload()));
    const out = el("p", { class: "forum-error", role: "alert" });
    const yes = btn("Yes, I agree", async () => {
      const r = await run(yes, out, () => call("POST", "terms", { version: Number(text.dataset.version) }));
      if (r.ok) location.replace(location.pathname + location.search); // not reload(): that opens the list as far down as this button was
    }, "btn-primary");
    return show(el("div", { class: "mods-gate" }, what, el("p", null, "Please read the terms. You say yes once; we ask again only when they change."), text, el("p", { class: "mods-say" }, RISK), el("div", { class: "mods-do" }, yes), out));
  }

  // ---- the list ----

  async function list() {
    title("Mods");
    const get = (k, d = "") => params.get(k) || d;
    const q = el("input", { class: "forum-input", type: "search", placeholder: "Search by name, author or text", "aria-label": "Search", maxlength: "60", value: get("q") });
    const grid = el("ul", { class: "mods-grid" }), count = el("span", { role: "status" }), pages = el("div", { class: "mods-pages" });
    const sort = select({ new: "Newest", popular: "Most popular", updated: "Recently updated", name: "By name" }, get("sort", "new"));
    const span = select({ day: "Last 24 hours", week: "Last week", month: "Last month", year: "Last year", all: "All time" }, get("in", "all"));
    const type = select({ "": "All types" }, ""), shelf = select({ "": "Finished or not" }, "");
    for (const [x, t] of [[sort, "Order"], [span, "Popular in"], [type, "Type"], [shelf, "Finished or in progress"]]) x.setAttribute("aria-label", t);
    const fits = el("input", { type: "checkbox" }), fitsLabel = el("label", { class: "mods-check", hidden: true }, fits, el("span"));
    let page = Number(get("page")) || 1, turn = 0, known = null;

    async function load() {
      const p = new URLSearchParams(), popular = sort.value === "popular", spanned = popular && span.value !== "all";
      for (const [k, v] of [["q", q.value.trim()], ["type", type.value], ["shelf", shelf.value], ["sort", sort.value === "new" ? "" : sort.value], ["in", spanned ? span.value : ""], ["fits", fits.checked && known], ["page", page > 1 && page]]) if (v) p.set(k, v);
      span.hidden = !popular;
      const mine = ++turn, r = await call("GET", "list?" + p);
      if (mine !== turn) return;
      if (!r.ok) { count.textContent = r.data.message; grid.replaceChildren(); pages.replaceChildren(btn("Try again", load)); return; }
      const d = r.data;
      if (type.options.length === 1) { // the first answer brings the types, and with them what the address asked for
        for (const [v, t] of Object.entries(d.types)) type.append(el("option", { value: v }, t));
        for (const [v, t] of Object.entries(d.shelves)) shelf.append(el("option", { value: v }, t));
        known = game.game || d.game;
        fitsLabel.lastChild.textContent = game.game ? "Fits my game (" + known + ")" : "Fits version " + known;
        fitsLabel.hidden = !known;
        if (Object.hasOwn(d.types, get("type"))) type.value = get("type");
        if (Object.hasOwn(d.shelves, get("shelf"))) shelf.value = get("shelf");
        fits.checked = !!known && get("fits") === known;
        if (type.value || shelf.value || fits.checked) return load();
      }
      history.replaceState(null, "", String(p) ? "?" + p : "./");
      count.textContent = many(d.total, "mod");
      grid.replaceChildren(...d.mods.map((m) => card(m, d, known, spanned ? span.selectedOptions[0].textContent.toLowerCase() : null)));
      if (!d.mods.length) grid.replaceChildren(el("li", { class: "mods-dim" }, String(p) ? "Nothing fits this search." : "There are no mods here yet. Yours could be the first."));
      const go = (n) => { page = n; load(); scrollTo(0, 0); };
      pages.replaceChildren(...(d.pages > 1 ? [d.page > 1 && btn("Back", () => go(d.page - 1)), el("span", { class: "mods-dim" }, "Page " + d.page + " of " + d.pages), d.page < d.pages && btn("Next", () => go(d.page + 1))].filter(Boolean) : []));
    }
    const again = () => { page = 1; load(); };
    let wait = 0;
    q.addEventListener("input", () => { clearTimeout(wait); wait = setTimeout(again, 250); });
    for (const x of [sort, span, type, shelf, fits]) x.addEventListener("change", again);
    show(el("p", { class: "mods-say" }, RISK), el("div", { class: "mods-find" }, q, type, shelf, sort, span), el("div", { class: "mods-under" }, count, fitsLabel), grid, pages);
    redraw = load;
    await load();
  }

  function card(m, d, version, lately) {
    const f = fit(m, version), have = game.of(m.id);
    const state = have ? fitLine(have.state === "busy" ? { text: "Installing", good: true } : have.version < m.release.version ? { text: "Installed, and there is an update", good: false } : { text: "Installed", good: true }) : f && fitLine(f);
    return el("li", null, el("a", { class: "mods-card", href: "./?m=" + m.id },
      el("img", { class: "mods-shot", src: m.picture, alt: "", loading: "lazy" }),
      el("span", { class: "mods-card-text" }, el("strong", null, m.title), el("span", null, d.types[m.type] + " by " + m.by + (m.shelf === "progress" ? ", in progress" : "")), el("span", null, m.summary), state,
        el("span", { class: "mods-foot" }, el("span", { class: "mods-count" }, lately ? many(m.lately, "download") + ", " + lately + "; " + m.installs.toLocaleString() + " in all" : many(m.installs, "download")), el("span", null, size(m.release.bytes))))));
  }

  // ---- one mod ----

  async function one(id) {
    const r = await call("GET", "mod/" + id);
    if (!r.ok) return lost(r);
    const m = r.data, v = m.release;
    title(m.title);
    const big = el("img", { class: "mods-big", alt: "Picture 1 of " + m.title, src: m.pictures[0] && m.pictures[0].large });
    const thumbs = m.pictures.length > 1 && el("div", { class: "mods-thumbs" }, m.pictures.map((p, i) => el("button", { type: "button", "aria-label": "Picture " + (i + 1), "aria-current": i === 0 ? "true" : "false", on: { click: (e) => {
      big.src = p.large;
      big.alt = "Picture " + (i + 1) + " of " + m.title;
      for (const b of e.currentTarget.parentNode.children) b.setAttribute("aria-current", b === e.currentTarget ? "true" : "false");
    } } }, el("img", { src: p.small, alt: "" }))));
    const shownFiles = v || m.releases[0], files = shownFiles && filesOf(m, shownFiles);
    const acts = el("div"), releases = el("div"), f = v && fit(m, game.game || m.game);
    redraw = () => {
      acts.replaceChildren(...(v && m.state === "shown" ? gameActs(m) : [el("p", null, "It is not in the list.")]));
      releases.replaceChildren(...m.releases.map((x) => releaseRow(x, m)));
    };
    redraw();
    const facts = [["By", m.by || "a deleted account"], ["Type", m.types[m.type]], ["State", m.shelves[m.shelf]], v && ["Version", v.label], v && ["Size", size(v.bytes) + ", " + many(v.files, "file")], ["Downloads", m.installs.toLocaleString()],
      m.madeFor && ["Made for", m.madeFor + (m.worksTo && m.worksTo !== m.madeFor ? ", works up to " + m.worksTo : "")], m.listed && ["Listed", day(m.listed)], ["Updated", day(m.updated)],
      v && v.replaces > 0 && ["Replaces", many(v.replaces, "file") + " of the game while it is on"], ["Comes from", m.host], m.page && ["More", el("a", { href: m.page, target: "_blank", rel: "noopener nofollow ugc" }, new URL(m.page).hostname)]];
    show(
      m.state !== "shown" && el("p", { class: "mods-found is-bad" }, (m.state === "gone" ? "Taken down" : "Hidden") + (m.stateWhy ? ": " + m.stateWhy : "") + ". Only its author and the team see this page."),
      el("div", { class: "mods-one" },
        el("div", null, big, thumbs, el("h3", null, "About it"), el("p", { class: "mods-text" }, m.summary + (m.description ? "\n\n" + m.description : "")), el("h3", null, "Who made what"), el("p", { class: "mods-text" }, m.credits), files && el("h3", null, "Files"), files, el("h3", null, "Releases"), releases),
        el("div", null, acts, f && el("p", null, fitLine(f)), el("dl", { class: "mods-facts" }, facts.filter(Boolean).flatMap(([a, b]) => [el("dt", null, a), el("dd", null, b)])),
          el("p", { class: "mods-dim" }, "At your own risk. The files are not on our machines: " + m.host + " sends them, and sees your IP address."),
          m.mine || m.staff ? ownActs(m, !m.mine) : null, m.mine ? null : reportBox(m))));
  }

  // the files of a release and their sizes. In the game, when an older release of the mod is there: against that one
  function filesOf(m, x) {
    const box = el("div", null, el("p", { class: "mods-dim" }, "Loading\u2026")), have = inGame ? game.of(m.id) : null;
    call("GET", "mod/" + m.id + "/files/" + x.version + (have && have.version && have.version < x.version ? "?since=" + have.version : "")).then((r) => box.replaceChildren(r.ok ? window.H9ModFiles(r.data.files, r.data.against) : el("p", { class: "mods-dim" }, r.data.message)));
    return box;
  }

  function gameActs(m) {
    if (!inGame) return [el("p", null, "Install it in the game: Browse Content in the main menu.")];
    const have = game.of(m.id), n = m.release.version, send = (what, version) => () => game.send(what, m.id, version), out = [];
    if (have && have.state === "busy") return [el("p", { role: "status" }, "Installing: " + have.percent + "%")];
    if (!have || (have.state === "failed" && !have.version)) out.push(btn("Install", send("install", n), "btn-primary"));
    else {
      if (have.version < n) out.push(btn("Update to " + m.release.label, send("update", n), "btn-primary"));
      out.push(have.on ? btn("Turn off", send("off")) : btn("Turn on", send("on")), btn("Uninstall", send("remove")));
    }
    const said = have && (have.state === "restart" ? "Done. It counts from the next start of the game." : have.state === "failed" ? have.text : have.on === false ? "Installed, and switched off." : null);
    return [el("div", { class: "mods-do" }, out), said && el("p", { role: "status" }, said)].filter(Boolean);
  }

  const STATES = { waiting: "Waiting for us to look at it", returned: "Sent back", blocked: "Blocked by us", withdrawn: "Withdrawn" };
  function releaseRow(x, m) {
    const have = inGame && x.state === "out" ? game.of(m.id) : null, other = have && have.version !== x.version && have.state !== "busy" && x.version !== m.release.version;
    return el("div", { class: "mods-release" }, el("p", null, el("b", null, x.label), ", " + day(x.published) + ", " + size(x.bytes) + (STATES[x.state] ? ". " + STATES[x.state] + (x.reason ? ": " + x.reason : "") : "")), x.notes && el("p", { class: "mods-text mods-dim" }, x.notes),
      m.releases.length > 1 && el("button", { type: "button", class: "forum-act", on: { click: (e) => e.currentTarget.replaceWith(filesOf(m, x)) } }, "Files and what changed"),
      other && btn("Go back to this one", () => game.send("update", m.id, x.version)));
  }

  function reportBox(m) {
    const box = el("div");
    const open = () => {
      const kind = select({ "": "Choose what is wrong", ...m.kinds }, ""), text = el("textarea", { class: "forum-textarea", maxlength: "2000" }), out = el("p", { class: "forum-error", role: "alert" });
      const go = btn("Send the report", async () => {
        const r = await run(go, out, () => call("POST", "mod/" + m.id + "/report", { kind: kind.value, text: text.value }));
        if (r.ok) box.replaceChildren(el("p", { class: "forum-done", role: "status" }, "Thank you. We look at it."));
      }, "btn-primary");
      box.replaceChildren(el("div", { class: "mods-ask" }, field("What is wrong", kind), field("Tell us more", text, "Only the team reads this."), el("p", { class: "mods-hint" }, "Is it your own work? Use the ", link("takedown request", "./?v=claim&m=" + m.id), ". We honor them."), go, out));
      kind.focus();
    };
    box.append(el("button", { type: "button", class: "forum-act", on: { click: open } }, "Report this mod"));
    return box;
  }

  // Edit, new release, hide, show, take down: for its author, and for the team
  function ownActs(m, staff) {
    const box = el("div"), row = el("div", { class: "mods-do" }), out = el("p", { class: "forum-error", role: "alert" });
    if (!staff && !m.staff && m.stateBy === "staff") return el("p", { class: "mods-hint" }, "The team " + (m.state === "gone" ? "took this mod down" : "hid this mod") + ", so only the team can change that. Reason: " + m.stateWhy);
    const asStaff = staff || m.stateBy === "staff";
    const act = async (button, what, body) => { const r = await run(button, out, () => call("POST", "mod/" + m.id + "/" + what, body)); if (r.ok) location.reload(); };
    const ask = (what, words, label) => {
      const why = asStaff && el("input", { class: "forum-input", maxlength: "120" });
      const go = btn(label, () => act(go, what, { sure: true, why: why ? why.value : undefined }), "btn-primary");
      const panel = el("div", { class: "mods-ask" }, el("p", null, words), why && field("Why", why, "Its author reads this and, after a take-down, so do the players who have it."), el("div", { class: "mods-do" }, go, btn("Cancel", () => panel.remove())));
      box.querySelector(".mods-ask")?.remove();
      row.after(panel);
    };
    if (m.state !== "gone") row.append(link("Edit", "./?v=edit&m=" + m.id, "btn btn-ghost"));
    if (!staff && m.state !== "gone") row.append(btn("New release", () => releaseBox(m, row)));
    if (m.state === "shown") row.append(btn("Hide", () => ask("hide", "It leaves the list and nobody new can get it. Players who have it keep it. You can show it again.", "Hide it")));
    else { const b = btn(m.state === "gone" ? "Put it back in the list" : "Show it again", () => act(b, "show", {})); row.append(b); }
    if (m.state !== "gone") row.append(btn("Take down", () => ask("takedown", "It leaves the list, and the game deletes it for every player who has it, the next time they are online. They have to install it again if you put it back.", "Take it down")));
    box.append(row, out);
    return box;
  }

  function yesBox() {
    const i = el("input", { type: "checkbox" });
    return { i, label: el("label", { class: "mods-yes" }, i, el("span", null, "Everything in it belongs to me and is mine to share.")) };
  }

  function releaseBox(m, after) {
    after.parentNode.querySelector(".mods-ask")?.remove();
    const found = el("div"), notes = el("textarea", { class: "forum-textarea", maxlength: "4000" }), own = yesBox(), out = el("p", { class: "forum-error", role: "alert" });
    notes.style.minHeight = "5rem";
    const forGame = (v) => el("input", { class: "forum-input", maxlength: "12", placeholder: "1.75", value: v || "" }), madeFor = forGame(m.madeFor), worksTo = forGame(m.worksTo);
    const go = btn("Send it out", async () => {
      const r = await run(go, out, () => call("POST", "mod/" + m.id + "/release", { owns: own.i.checked, notes: notes.value, madeFor: madeFor.value, worksTo: worksTo.value }));
      if (r.ok) box.replaceChildren(el("p", { class: "forum-done", role: "status" }, r.data.state === "out" ? "Version " + r.data.label + " is out." : "We look at version " + r.data.label + " first, because its key or name is new to us. Players keep the one they have until then."), btn("Done", () => location.reload()));
      else if (r.data.problems) found.replaceChildren(foundBox(r.data));
    }, "btn-primary");
    const look = btn("Look at it", async () => {
      const r = await run(look, out, () => call("POST", "look", { store: m.store, id: m.id }));
      if (!r.ok) return;
      found.replaceChildren(foundBox(r.data));
      if (!notes.value) notes.value = r.data.notes;
    });
    const box = el("div", { class: "mods-ask" }, el("p", null, "Publish in DeltaPatcher, upload the folder to the same address, then send it out here. Signed with your key, it goes out as soon as the automatic checks pass."),
      el("p", { class: "mods-hint" }, "An update has a new version number. A shadow patch has new files under the same number. To go back, publish the older files again in DeltaPatcher."),
      el("p", { class: "mods-text" }, m.store), el("div", null, look), found, field("What is new", notes, "Players read this. Leave it empty for a quiet patch."),
      el("div", { class: "mods-two" }, field("Made for HAVOC 9 version", madeFor, "The game version you made this release with. 1.75 is every patch of it, 1.75b that patch and later ones."), field("Works up to", worksTo, "The newest one you tried it with, if it is another.")), own.label, el("div", { class: "mods-do" }, go, btn("Cancel", () => box.remove())), out);
    after.after(box);
  }

  function foundBox(d) {
    if (d.ok) return el("div", { class: "mods-found", role: "status" }, el("p", null, "Good: " + d.name + " " + d.label + ", " + many(d.files, "file") + ", " + size(d.bytes) + "." + (d.replaces ? " It replaces " + many(d.replaces, "file") + " of the game while it is on." : "")));
    return el("div", { class: "mods-found is-bad", role: "alert" }, el("p", null, "This has to change first:"), el("ul", null, d.problems.map((p) => el("li", null, (p.path ? p.path + ": " : "") + p.message))), d.more ? el("p", null, "and " + d.more + " more.") : null);
  }

  // ---- my mods ----

  async function mine() {
    title("My mods");
    const r = await call("GET", "mine");
    if (!r.ok) return stop(r.data.message);
    const d = r.data;
    show(d.barred && el("p", { class: "mods-found is-bad" }, "This account may not send in mods any more. Reason: " + d.barred), el("p", { class: "mods-say" }, "You can change, update, hide or take down each of your mods at any time."),
      d.mods.length ? d.mods.map((m) => {
        const last = m.releases[0];
        const state = m.state === "gone" ? "Taken down" : m.state === "hidden" ? "Hidden" : m.release ? "In the list" : last.state === "waiting" ? "We are looking at it. After that it appears in the list" : "Not in the list";
        return el("div", { class: "mods-mine" }, el("img", { class: "mods-shot", src: m.picture, alt: "" }), el("div", null, el("h2", null, link(m.title, "./?m=" + m.id)), el("p", null, state + (m.release ? ". Version " + m.release.label + ", " + many(m.installs, "download") : "") + "."),
          last.state === "returned" && el("p", { class: "mods-found is-bad" }, "We sent version " + last.label + " back: " + last.reason), last.state === "waiting" && m.release && el("p", null, "Version " + last.label + " waits for us, because its key or name is new."), ownActs(m)));
      }) : el("p", null, "You have none here yet. ", link("Add a mod", "./?v=add")));
  }

  // ---- adding and editing ----

  // The browser draws every picture again, in both sizes: nothing else that was in the file is sent.
  async function shrink(file) {
    let bmp;
    try { bmp = await createImageBitmap(file); } catch (e) { throw new Error(file.name + " is not a picture this browser can read. Use JPG or PNG."); }
    const draw = (side) => {
      const k = Math.min(1, side / Math.max(bmp.width, bmp.height)), c = el("canvas", { width: Math.max(1, Math.round(bmp.width * k)), height: Math.max(1, Math.round(bmp.height * k)) });
      c.getContext("2d").drawImage(bmp, 0, 0, c.width, c.height);
      return c;
    };
    const blob = (c, type, q) => new Promise((done) => c.toBlob(done, type, q));
    let large, small;
    for (let side = LARGE; side > 300; side *= 0.8) { large = await blob(draw(side), "image/jpeg", 0.86); if (large.size <= LARGE_BYTES) break; }
    for (let side = SMALL; side > 80; side *= 0.85) { small = await blob(draw(side), "image/png"); if (small.size <= SMALL_BYTES) break; }
    const text = (b) => new Promise((done) => { const f = new FileReader(); f.onload = () => done(f.result.split(",")[1]); f.readAsDataURL(b); });
    return { show: URL.createObjectURL(large), send: { large: await text(large), small: await text(small) } };
  }

  function picturePicker(have) {
    const pics = have.map((p) => ({ show: p.small, send: { hash: p.hash } })), row = el("div", { class: "mods-pics" }), out = el("p", { class: "forum-error", role: "alert" });
    let changed = false;
    const input = el("input", { type: "file", accept: "image/png,image/jpeg", multiple: true, hidden: true, "aria-label": "Pictures", on: { change: async () => {
      out.textContent = "";
      for (const f of [...input.files]) {
        if (pics.length >= 5) { out.textContent = "At most five pictures."; break; }
        try { pics.push(await shrink(f)); } catch (e) { out.textContent = e.message; }
      }
      input.value = "";
      touch();
    } } });
    const add = btn("Add pictures", () => input.click());
    const act = (text, fn) => el("button", { type: "button", class: "forum-act", on: { click: () => { fn(); touch(); } } }, text);
    function draw() {
      row.replaceChildren(...pics.map((p, i) => el("div", { class: "mods-pic" }, el("img", { src: p.show, alt: "Picture " + (i + 1) }), i > 0 && act("Make it first", () => pics.unshift(...pics.splice(i, 1))), act("Remove", () => pics.splice(i, 1)))));
      add.disabled = pics.length >= 5;
    }
    function touch() { changed = true; draw(); }
    draw();
    return { box: el("div", null, row, el("div", { class: "mods-do" }, add), input, el("p", { class: "mods-hint" }, "One to five, JPG or PNG. The first one is shown in the list. The pictures are kept on havoc9.org; your mod's files are not."), out), value: () => pics.map((p) => p.send), changed: () => changed };
  }

  function form(m, d, done) {
    const isNew = !m;
    const input = (max, value, extra) => el("input", { class: "forum-input", maxlength: String(max), value: value || "", ...extra });
    const area = (max, value, rem) => { const a = el("textarea", { class: "forum-textarea", maxlength: String(max), value: value || "" }); a.style.minHeight = rem + "rem"; return a; };
    const store = input(300, m && m.store, { id: "mods-store", type: "url", placeholder: "https://mods.example.net/night-market/", required: true });
    const name = input(60, m && m.title, { required: true }), type = select({ "": "Choose", ...d.types }, m ? m.type : ""), shelf = select(d.shelves, m ? m.shelf : "finished"), summary = input(200, m && m.summary, { required: true });
    const about = area(6000, m && m.description, 9), credits = area(3000, m && m.credits, 5), page = input(300, m && m.page, { type: "url", placeholder: "https://" });
    const madeFor = input(12, m ? m.madeFor : d.game, { placeholder: "1.75" }), worksTo = input(12, m && m.worksTo, { placeholder: "1.75" });
    const notes = area(4000, "", 5), pics = picturePicker(m ? m.pictures : []), own = yesBox(), found = el("div"), out = el("p", { class: "forum-error", role: "alert" });
    const look = btn("Look at it", async () => {
      found.replaceChildren(el("p", { role: "status" }, "Looking at your release\u2026"));
      const r = await run(look, out, () => call("POST", "look", { store: store.value }));
      found.replaceChildren(r.ok ? foundBox(r.data) : el("p", { class: "mods-found is-bad" }, r.data.message));
      out.textContent = "";
      if (!r.ok) return;
      store.value = r.data.store;
      name.value = name.value || r.data.name;
      notes.value = notes.value || r.data.notes;
    });
    const send = el("button", { type: "submit", class: "btn btn-primary" }, isNew ? "Send in" : "Save");
    return el("form", { on: { submit: async (e) => {
      e.preventDefault();
      const body = { title: name.value, type: type.value, shelf: shelf.value, summary: summary.value, description: about.value, credits: credits.value, page: page.value, store: store.value, madeFor: madeFor.value, worksTo: worksTo.value };
      const r = await run(send, out, async () => {
        if (isNew) return call("POST", "submit", { ...body, notes: notes.value, owns: own.i.checked, pictures: pics.value() });
        const a = await call("PUT", "mod/" + m.id, body);
        return a.ok && pics.changed() ? call("PUT", "mod/" + m.id + "/pictures", { pictures: pics.value() }) : a;
      });
      if (r.ok) done();
      else if (r.data.problems) { found.replaceChildren(foundBox(r.data)); found.scrollIntoView({ block: "center" }); }
    } } },
    el("fieldset", null, el("legend", null, "Where it is"), el("div", null, el("label", { class: "forum-label", for: "mods-store" }, "Address of your release"), el("div", { class: "mods-with" }, store, isNew && look),
      el("p", { class: "mods-hint" }, isNew ? "The folder DeltaPatcher made, on your own web space. We read it there; the files are not uploaded to us." : "If you move your release, put it at the new address first.")), found),
    el("fieldset", null, el("legend", null, "What it is"), field("Name", name), el("div", { class: "mods-two" }, field("Type", type), field("State", shelf)), field("In one sentence", summary, "Shown in the list."), field("Description", about),
      field("Who made what", credits, "Name everybody whose work is in it. All of it must be yours to share."), field("Your own page for it", page, "If you have one."), el("div", { class: "mods-two" }, field("Made for version", madeFor), field("Works up to version", worksTo))),
    el("fieldset", null, el("legend", null, "Pictures"), pics.box),
    isNew && el("fieldset", null, el("legend", null, "This release"), field("What is new", notes, "Taken from DeltaPatcher when you wrote it there.")),
    el("div", null, isNew && own.label, isNew && el("p", { class: "mods-hint" }, "We honor takedown requests: a mod that uses somebody else's work without permission is hidden and taken down."), el("div", { class: "mods-do" }, send, link("Cancel", m ? "./?m=" + m.id : "./", "btn btn-ghost")), out));
  }

  async function add() {
    title("Add a mod");
    const r = await call("GET", "mine");
    if (!r.ok) return stop(r.data.message);
    if (r.data.barred) return stop("This account may not send in mods any more. Reason: " + r.data.barred);
    const f = form(null, r.data, () => {
      show(el("div", { class: "mods-gate" }, el("h2", null, "We have it"), el("p", null, "A person looks at your first release and at your key. Then it appears in the list. Your later releases go out without waiting."), el("div", { class: "mods-do" }, link("My mods", "./?v=mine", "btn btn-primary"))));
      scrollTo(0, 0);
    });
    show(el("div", { class: "mods-form" }, f, el("aside", { class: "mods-aside" }, el("h3", null, "How it works"), el("ol", null,
      el("li", null, "Put your files in a folder, laid out as in the game: maps, mapconfigs, models, sound, sprites, materials, gfx/env, media."),
      el("li", null, "Run publish_a_mod.bat from the folder mods_publishing in your game (Linux and macOS: publish_a_mod.sh). It checks the folder, signs it with your key and puts it on your own server or web space (https). Keep a copy of the key."),
      el("li", null, "Give us the address here. The script has copied it for you.")),
      el("p", null, el("a", { href: "https://github.com/2cwldys/HAVOC-NINE/wiki/MODS_PUBLISHING", target: "_blank", rel: "noopener" }, "The full guide, step by step"), ", also for doing it by hand with ", el("a", { href: "https://github.com/2cwldys/deltapatcher", target: "_blank", rel: "noopener" }, "DeltaPatcher"), "."),
      el("h3", null, "What may be in it"), el("p", null, "Maps and their map configs, models, sounds, music, sprites and textures. No programs, plugins, other configs or archives. Maps and map configs need names that the game does not use."),
      el("h3", null, "Yours to share"), el("p", null, "Everything in it must belong to you. None of the mod files are hosted on our machines, and people download them at their own risk."), el("p", null, link("Read the terms", "./?v=terms")))));
  }

  async function edit(id) {
    const r = await call("GET", "mod/" + id);
    if (!r.ok) return stop(r.data.message);
    if (!r.data.mine && !r.data.staff) return stop("Only its author can change it.");
    title("Edit " + r.data.title);
    return show(el("div", { class: "mods-form" }, form(r.data, r.data, () => { location.href = "./?m=" + id; }), el("aside", { class: "mods-aside" }, el("p", null, "Changes to the texts and pictures are seen at once. New files go out with New release, on the mod's page."))));
  }

  function claim() {
    title("Takedown request");
    const id = /^\d{1,10}$/.test(params.get("m") || "") ? params.get("m") : null;
    const about = el("input", { class: "forum-input", maxlength: "200", value: id ? "Mod " + id : "" }), work = el("textarea", { class: "forum-textarea", maxlength: "4000" }), contact = el("input", { class: "forum-input", maxlength: "200" }), out = el("p", { class: "forum-error", role: "alert" });
    const trap = el("input", { type: "text", name: "homepage_2", tabindex: "-1", autocomplete: "off" }); // nobody sees it; a program that fills in every field does
    const go = btn("Send the request", async () => {
      const r = await run(go, out, () => call("POST", "claim", { about: about.value, work: work.value, contact: contact.value, mod: id ? Number(id) : undefined, empty: trap.value }));
      if (r.ok) show(el("p", { class: "forum-done", role: "status" }, "We have it. An admin reads it and hides the mod while we look into it. We reach you the way you wrote down."));
    }, "btn-primary");
    show(el("div", { class: "mods-gate" }, el("p", { class: "mods-say" }, "We honor takedown requests. If a mod uses your work without permission, tell us here. You need no account."),
      el("div", { class: "mods-ask" }, field("Which mod", about, "Its name or its address on this site."), field("Your work, and what the mod uses of it", work), field("How we reach you", contact, "An address, or your name on Discord or the forum. Only the team sees it."), el("div", { hidden: true, "aria-hidden": "true" }, trap), el("div", null, go), out)));
  }

  // ---- for admins: approving, reports, takedown requests. The same screen as the admin panel's Mods tab (admin/mods.js) ----

  async function staff() {
    title("Mods: admin");
    const there = await new Promise((done) => document.head.append(el("script", { src: "../admin/mods.js?v=1273", on: { load: () => done(true), error: () => done(false) } })));
    if (!there) return stop(OFFLINE);
    const section = el("div", { class: "forum-page" }); // its small buttons are that sheet's
    show(section);
    const button = (label, fn, kind) => el("button", { type: "button", class: kind === "primary" ? "btn btn-primary btn-sm" : "forum-act" + (kind === "danger" ? " is-danger" : ""), on: { click: fn } }, label);
    return window.H9AdminMods(section, {
      el, button, call: (method, path, body) => call(method, path.replace(/^mods\//, ""), body), problem: (r) => r.data.message || OFFLINE,
      box: (name, ...kids) => el("div", { class: "panel-box" }, name && el("h3", null, name), ...kids), field: (label, input) => el("label", null, el("span", { class: "forum-label" }, label), input),
      input: (props = {}) => el("input", { class: "forum-input", type: "text", ...props }), note: () => el("p", { class: "forum-error", role: "alert" }),
      when: (iso) => (iso ? new Date(iso).toLocaleString(undefined, { year: "numeric", month: "short", day: "numeric", hour: "2-digit", minute: "2-digit" }) : "-"),
    });
  }

  // ---- start ----

  (async () => {
    const [found, r] = await Promise.all([game.start(() => redraw()), call("GET", "terms")]);
    inGame = found;
    if (inGame) document.body.classList.add("in-game");
    if (!r.ok) return lost(r);
    me = r.data;
    if (inGame || (me.account && me.account.game)) document.body.classList.add("in-game");
    if (inGame && me.agreed) game.agreed(me.version); // the game notes it in terms_seen.ini; here only the account's stored Yes counts
    const id = /^\d{1,10}$/.test(params.get("m") || "") ? Number(params.get("m")) : null, asked = params.get("v");
    const view = asked === "edit" && id ? "edit" : ["mine", "add", "terms", "claim", "staff"].includes(asked) ? asked : id ? "one" : "list";
    for (const a of $("modsTabs").querySelectorAll("a")) a.classList.toggle("active", a.dataset.view === view);
    const usable = me.open || !!(me.account && me.account.early);
    const admin = !!(me.account && me.account.admin);
    $("modsStaff").hidden = !admin;
    $("modsTabs").hidden = !usable && !me.account && view !== "claim";
    if (admin) call("GET", "todo").then((t) => { const n = t.ok ? t.data.waiting + t.data.reports + t.data.claims : 0; if (n) $("modsStaff").textContent = "Admin (" + n + ")"; });
    if (view === "terms") { title("Terms"); return show((await terms()) || el("p", { class: "forum-error", role: "alert" }, NO_TERMS)); }
    if (view === "staff") return admin ? staff() : stop("This part is for admins. Sign in with an admin account.");
    if (view === "claim") return claim();
    if (view === "mine" && me.account) return mine(); // also with new terms not read yet: an author can always hide or take down their own
    if (!usable || !me.account || !me.agreed) return gate();
    return { add, edit, one, list }[view](id);
  })();
})();
