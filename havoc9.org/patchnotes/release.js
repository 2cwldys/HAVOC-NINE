// HAVOC9: one release's patch notes on a page of their own: patchnotes/#1.75, or the newest release without a version; #all: the list of all of them. The downloads page
// and the Discord post link here. Reads GET /api/forum/patchnotes and draws it with assets/forum-render.js (createElement and textContent
// only). The notes are changed on the downloads page or in the admin panel, not here.
(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const say = (text) => { $("notesMsg").textContent = text; $("notesMsg").hidden = !text; };
  let view = null;

  function draw() {
    const entries = view.page.entries || [];
    if (location.hash === "#all") {
      $("notesRelease").textContent = "";
      say(entries.length ? "" : "No patch notes yet.");
      document.title = "Patch notes \u00b7 HAVOC 9";
      $("notesMoreTitle").textContent = "All releases";
      $("notesMore").hidden = !window.H9ForumRender.patchNotesList(view, $("notesList"), "", " ");
      return;
    }
    $("notesMoreTitle").textContent = "Other releases";
    const asked = /^#([\w.-]+)$/.exec(location.hash);
    const version = asked ? asked[1] : (entries[0] && entries[0].version) || "";
    const there = window.H9ForumRender.patchNotesRelease(view, version, $("notesRelease"));
    say(there ? "" : version ? "There are no patch notes for " + version + "." : "No patch notes yet.");
    document.title = (there ? version + " patch notes" : "Patch notes") + " \u00b7 HAVOC 9";
    $("notesMore").hidden = !window.H9ForumRender.patchNotesList(view, $("notesList"), "", version);
  }

  async function load() {
    try {
      const r = await fetch("../api/forum/patchnotes", { headers: { Accept: "application/json" }, credentials: "same-origin", cache: "no-store" });
      if (r.status === 200) view = await r.json();
    } catch (e) {
      // said below
    }
    if (!view || !view.page) return say("The notes could not be read. Try again in a minute.");
    draw();
    addEventListener("hashchange", () => { draw(); scrollTo(0, 0); });
  }

  load();
})();
