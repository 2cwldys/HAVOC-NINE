// HAVOC9: the Admin tab of the mods page, and the Mods tab of the admin panel (docs/MODS_SITE.txt, section 4): approving what waits, all
// releases with what changed, reports, takedown requests, all mods, and barring an account. Hide, show and take down are on the mod's own page (mods/?m=<number>). admin.js and
// mods/mods.js call window.H9AdminMods with their own small parts.
"use strict";
window.H9AdminMods = (section, { el, box, button, call, problem, when, field, input, note }) => {
  const VIEWS = { waiting: "Waiting", releases: "All releases", reports: "Reports", claims: "Takedown requests", all: "All mods" };
  const link = (m) => (m ? el("a", { href: "../mods/?m=" + m.id, target: "_blank", rel: "noopener", text: m.title }) : "a mod that is gone");
  const head = (...kids) => el("div", { class: "panel-item-head" }, el("span", null, ...kids));
  const said = (t) => el("div", { class: "panel-snapshot", text: t });
  const ok = (r) => r.status >= 200 && r.status < 300;
  const act = async (out, r, then) => { const x = await r; if (ok(x)) return then(x.data); out.textContent = problem(x); };

  async function show(view) {
    const res = await call("GET", "mods/staff/" + view);
    if (!ok(res)) return section.replaceChildren(el("p", { class: "forum-error", text: problem(res) }));
    const d = res.data, body = el("div");
    const tabs = el("div", { class: "panel-tabs" }, Object.entries(VIEWS).map(([v, t]) => el("button", { type: "button", "aria-selected": v === view ? "true" : "false", text: t + (d.counts[v] ? " (" + d.counts[v] + ")" : ""), on: { click: () => show(v) } })));
    const state = !d.open && "The page is closed to everybody but admins (Site tab)."
      , keys = !d.keys.canMake && (!d.keys.approval || !d.keys.list) && "Not set up on this server yet: " + [!d.keys.approval && "the approval key", !d.keys.list && "the key for the taken-down list"].filter(Boolean).join(" and ") + ". See docs\\MODS_SITE.txt.";
    section.replaceChildren(...[...[state, keys].filter(Boolean).map((t) => el("p", { class: "forum-row-meta", text: t })), d.keys.canMake && setUp(() => show(view)), d.keys.here && el("p", { class: "forum-row-meta", text: "The key for the game (safe to share; it is built into the game): " + d.keys.public }), tabs, body].filter(Boolean));
    const draw = { waiting, releases, reports, claims, all }[view];
    if (!d.items.length) body.append(el("p", { class: "forum-row-meta", text: "Nothing here." }));
    for (const x of d.items) body.append(draw(x, () => show(view), d));
    if (view === "all") body.append(barBox());
  }

  function setUp(again) {
    const out = note();
    return box("Set up approvals", el("p", { class: "forum-row-meta", text: "Press this once. The site then makes a stamp of its own, and the game installs only mods that you approved with it. Afterwards a line called the key for the game appears here: it goes into the next game update. The stamp itself stays on the server and in its backups." }),
      el("div", { class: "panel-actions" }, button("Set up approvals", () => act(out, call("POST", "mods/keys", {}), again), "primary")), out);
  }

  // Check every file, try them, approve: all of it here, with the key on the server
  function approving(d, path, out, again) {
    const at = el("p", { class: "forum-row-meta", role: "status" }), mb = (n) => (n / 1048576).toFixed(1);
    const check = button("1. Check every file", () => { check.disabled = true; act(out, call("POST", path + "/check", {}), (x) => draw(x.check)).then(() => { check.disabled = false; }); }, "primary");
    const get = el("a", { class: "btn btn-ghost btn-sm", href: "/api/" + path + "/files", text: "2. Download it to try it", hidden: true });
    const yes = button("3. Approve", () => act(out, call("POST", path, { action: "approve" }), again), "primary");
    const last = el("div", { hidden: true }, el("div", { class: "panel-actions" }, yes));
    function draw(c) {
      const good = !!c && c.state === "ok";
      check.hidden = !!c && c.state !== "bad";
      get.hidden = last.hidden = !good;
      at.textContent = !c ? "The site fetches every file from the author's host once, checks it and keeps none." : c.state === "running" ? "Checking: " + c.done + " of " + c.files + " files, " + mb(c.bytes) + " of " + mb(c.total) + " MB."
        : good ? "All " + c.files + " files are there and are what they say. The check does not see what a map shows or a sound says: unpack the ZIP into ts_mods\\local\\ and look at it in the game." : "Stopped: " + c.message;
      if (c && c.state === "running") setTimeout(async () => { if (!at.isConnected) return; const r = await call("GET", path + "/check"); if (ok(r)) draw(r.data.check); else draw({ state: "bad", message: problem(r) }); }, 1000);
    }
    queueMicrotask(() => draw(d.check));
    return [el("p", { class: "forum-row-meta", text: "Once it is approved, this author's later releases of this mod go out by themselves." }), at, el("div", { class: "panel-actions" }, check, get), last];
  }

  const facts = (r) => r.label + ", " + r.files + " files, " + Math.ceil(r.bytes / 1048576) + " MB, " + when(r.created);

  function waiting(x, again) {
    const row = el("div", { class: "panel-item" }, head(link(x.mod), " by " + (x.mod.by || "a deleted account") + ": " + facts(x.release)), el("p", { class: "forum-row-meta", text: x.first ? "Its first release." : "A known mod with a new key or name." }));
    const open = button("Look at it", async () => {
      const res = await call("GET", "mods/review/" + x.mod.id + "/" + x.release.version);
      if (!ok(res)) return row.append(el("p", { class: "forum-error", text: problem(res) }));
      open.remove();
      row.append(review(res.data, again));
    }, "primary");
    row.append(open);
    return row;
  }

  function review(d, again) {
    const out = note(), sig = input({ maxlength: "200", placeholder: "sig ..." }), why = input({ maxlength: "1000" }), path = "mods/review/" + d.mod.id + "/" + d.release.version;
    const save = button("Save the review sheet", () => {
      const a = el("a", { href: URL.createObjectURL(new Blob([JSON.stringify(d.sheet, null, 1)], { type: "application/json" })), download: "mod-" + d.mod.id + "-" + d.release.version + ".json" });
      a.click();
      URL.revokeObjectURL(a.href);
    });
    const change = d.against && ["added", "changed", "removed"].filter((k) => d.against[k].length).map((k) => k + ": " + d.against[k].join(", ")).join("\n");
    return box(null,
      d.newKey && el("p", { class: "forum-error", text: "Another key than the one approved before. Ask its author whether that is right, not only through this account." }),
      d.newName && el("p", { class: "forum-error", text: "Another name in DeltaPatcher. It was " + d.newName + "." }),
      el("p", { class: "forum-row-meta", text: "From " + d.mod.store + ". Key " + d.key + "." }), said(d.mod.summary + "\n\n" + d.mod.description + "\n\nWho made what: " + d.mod.credits),
      said(d.files.map((f) => f.path + "  " + f.size + (f.game ? "  replaces the game's own" : "")).join("\n")), change && said("Against " + d.against.label + "\n" + change),
      ...(d.here ? approving(d, path, out, again) : !d.canApprove ? [el("p", { class: "forum-row-meta", text: "It cannot be approved yet: set up approvals first, at the top of this page." })] : [el("p", { class: "forum-row-meta", text: "To approve: save the sheet, run mods-key.js review with it on your own PC, try the files in a game, then paste the line it prints. From then on this author's releases of this mod go out by themselves." }),
      el("div", { class: "panel-actions" }, save), field("The line that begins with sig", sig),
      el("div", { class: "panel-actions" }, button("Approve", () => act(out, call("POST", path, { action: "approve", approval: sig.value }), again), "primary"))]),
      field("Why it goes back (its author reads this)", why), el("div", { class: "panel-actions" }, button("Send it back", () => act(out, call("POST", path, { action: "return", why: why.value }), again), "danger")), out);
  }

  function releases(x, again) {
    const out = note(), why = input({ maxlength: "1000", placeholder: "Why" }), a = x.against, part = (k) => a[k].count && k + " " + a[k].count + ": " + a[k].first.join(", ") + (a[k].count > a[k].first.length ? " ..." : "");
    const row = el("div", { class: "panel-item" }, head(link(x.mod), " by " + (x.mod.by || "a deleted account") + ": " + facts(x.release) + (x.release.state === "blocked" ? ", blocked: " + x.release.reason : "")), el("p", { class: "forum-row-meta", text: a ? "Against " + a.label + ": " + (["added", "changed", "removed"].map(part).filter(Boolean).join("; ") || "nothing changed") : "The first one." }));
    if (x.release.state === "out") {
      const open = button("Block this release", () => open.replaceWith(el("div", { class: "panel-actions" }, why, button("Block it", () => act(out, call("POST", "mods/review/" + x.mod.id + "/" + x.release.version, { action: "block", why: why.value }), again), "danger"))), "danger");
      row.append(open, out);
    }
    return row;
  }

  const closing = (what, x, again) => {
    if (x.closed) return el("p", { class: "forum-row-meta", text: "Closed by " + (x.closed.by || "?") + ", " + when(x.closed.at) + ": " + x.closed.outcome });
    const out = note(), how = input({ maxlength: "500", placeholder: "What was done" });
    return el("div", null, el("div", { class: "panel-actions" }, how, button("Close it", () => act(out, call("POST", "mods/" + what + "/" + x.id + "/close", { outcome: how.value }), again))), out);
  };
  const reports = (x, again, d) => el("div", { class: "panel-item" }, head(link(x.mod), ": " + d.kinds[x.kind] + ", by " + (x.by || "a deleted account") + ", " + when(x.created)), said(x.text), closing("reports", x, again));
  const spam = (x, again) => {
    const out = note();
    return el("div", null, el("div", { class: "panel-actions" }, button("Spam: delete", () => act(out, call("POST", "mods/claims/" + x.id + "/delete", {}), again), "danger")), out);
  };
  const claims = (x, again) => el("div", { class: "panel-item" }, head(x.about, x.mod ? " (" : "", x.mod ? link(x.mod) : "", x.mod ? ")" : "", ", " + when(x.created)), said(x.work), el("p", { class: "forum-row-meta", text: "How to reach them: " + x.contact }), el("p", { class: "forum-row-meta", text: "The terms say: hide the mod while you look into it, and tell its author." }), closing("claims", x, again), spam(x, again));
  const all = (x) => el("div", { class: "panel-item" }, head(link(x), " by " + (x.by || "a deleted account") + ", " + x.installs + " downloads" + (x.state === "shown" ? (x.release ? "" : ", not in the list yet") : ", " + (x.state === "gone" ? "taken down" : "hidden") + " by " + (x.stateBy === "staff" ? "the team" : "its author") + (x.stateWhy ? ": " + x.stateWhy : ""))));

  function barBox() {
    const name = input({ maxlength: "32" }), why = input({ maxlength: "300" }), out = note();
    const go = (barred) => act(out, call("POST", "mods/bar", { username: name.value, barred, why: why.value }), () => { out.textContent = barred ? "Barred." : "Allowed again."; });
    return box("Who may send in mods", el("div", { class: "panel-grid" }, field("Username", name), field("Why", why)), el("div", { class: "panel-actions" }, button("Bar from sending in", () => go(true), "danger"), button("Allow again", () => go(false))), out);
  }

  return show("waiting");
};
