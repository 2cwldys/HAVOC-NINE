// HAVOC9: the terms of service. The page needs no script; this only makes the takedown form's name a link while the mods page is open.
(async () => {
  "use strict";
  try {
    const r = await fetch("../api/site", { credentials: "same-origin" }), site = r.ok ? await r.json() : null;
    const at = document.getElementById("termsForm");
    if (!at || !site || !site.mods || !site.mods.enabled) return;
    const a = document.createElement("a");
    a.href = "../mods/?v=claim";
    a.textContent = at.textContent;
    at.replaceChildren(a);
  } catch (e) { /* the words stay as they are */ }
})();
