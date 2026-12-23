// HAVOC9: the files of a mod's release with their sizes: green what was added, orange what changed, red what was removed against the release
// before. For the mod's own page (mods.js) and for approving (admin/mods.js). files: [{ path, size, is, was, game }], what changed first.
"use strict";
window.H9ModFiles = (files, against) => {
  const COLORS = { added: "#6fd37a", changed: "#ffa64d", removed: "#ff6b57" }, SIGNS = { added: "+", changed: "~", removed: "\u2212" }, FIRST = 300;
  const size = (n) => (n < 1024 ? n + " bytes" : n < 1048576 ? Math.round(n / 1024) + " KB" : n < 1073741824 ? (n / 1048576).toFixed(n < 10485760 ? 1 : 0) + " MB" : (n / 1073741824).toFixed(1) + " GB");
  const make = (tag, text, style) => { const e = document.createElement(tag); if (text) e.textContent = text; Object.assign(e.style, style || {}); return e; };
  const here = files.filter((f) => f.is !== "removed"), of = (is) => files.filter((f) => f.is === is).length;
  const box = make("div"), list = make("ul", "", { listStyle: "none", margin: "0.4rem 0 0", padding: "0.5rem 0.8rem", maxHeight: "24rem", overflowY: "auto", border: "1px solid var(--border)", fontFamily: "monospace", fontSize: "0.86rem", lineHeight: "1.55" });
  list.tabIndex = 0;
  list.setAttribute("aria-label", "Files");
  const row = (f) => {
    const li = make("li", "", { display: "flex", gap: "1rem", justifyContent: "space-between", color: COLORS[f.is] || "" });
    const name = make("span", "", { overflowWrap: "anywhere" });
    if (against) name.append(make("span", SIGNS[f.is], { display: "inline-block", width: "1.2em" }));
    name.append(make("span", f.path, { textDecoration: f.is === "removed" ? "line-through" : "" }));
    if (f.game) name.append(make("span", "  replaces the game's own", { color: "var(--text-dim)" }));
    if (f.is) li.title = f.is;
    li.append(name, make("span", f.is === "changed" && size(f.was) !== size(f.size) ? size(f.was) + " \u2192 " + size(f.size) : size(f.size), { whiteSpace: "nowrap" }));
    return li;
  };
  const head = make("p", here.length + (here.length === 1 ? " file, " : " files, ") + size(here.reduce((n, f) => n + f.size, 0)) + ".", { margin: "0" });
  if (against) {
    const parts = ["added", "changed", "removed"].filter(of);
    head.append(" Against " + against.label + ": ", ...(parts.length ? parts.flatMap((is, i) => [i ? ", " : "", make("span", of(is) + " " + is, { color: COLORS[is] })]) : ["the same files"]), ".");
  }
  list.append(...files.slice(0, FIRST).map(row));
  if (files.length > FIRST) {
    const li = make("li"), more = make("button", "Show the other " + (files.length - FIRST));
    more.type = "button";
    more.className = "forum-act";
    more.addEventListener("click", () => li.replaceWith(...files.slice(FIRST).map(row)));
    li.append(more);
    list.append(li);
  }
  box.append(head, list);
  return box;
};
