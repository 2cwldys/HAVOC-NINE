// HAVOC9: THE MODEL GOLDMINE (goldmine/). The player models of The Specialists Archive's ts-model-goldmine, each with a small picture and a
// sheet of it from all round (four by four, 22.5 degrees apart), which is only asked for when somebody turns the model.
//
// models.json (tools/goldmine/encode.py writes it, docs/GOLDMINE.txt): { repo, commit, angles, models: [[name, folder, file, picture, bytes, cover]] }
//   picture  the name of pics/<picture>.webp and pics/<picture>_s.webp; "" there is none
//   cover    0 shown; 1 grey until the visitor asks to see it; 2 grey, and there is no picture (tools/goldmine/cover.mjs sets it); 3 as 1, new
// /api/mods/goldmine/new (h9web's goldminenew.js): rows of the same kind, models that came into the archive after this list was made. They
// come first, and take the place of a row of the same name.
// goldmine-marks.json (h9web/bin/goldmine.js writes it on the server; no deploy touches it): { marks: { name: "hide" | "none" | "cover" | "show" } },
// on top of those covers
// goldmine-hidden.txt (kept by hand on the server, no deploy touches it either): the names of models that are not shown, one a line
//
// An admin who is signed in gets NSFW and Hide buttons at every model, and the hidden ones to look at; the server checks who presses them and
// writes the two files (h9web's goldminemarks.js).
//
// The game's Models tab (mods/models/) shows this same gallery and adds what installs. It sets window.goldExtra before this runs: ready() the
// list is there, keep(m) whether a model is listed, card(li, m) a new card, show(m) the one shown large. This puts list, every model, and
// refresh() into it.
(function () {
  "use strict";
  var grid = document.getElementById("goldGrid"), count = document.getElementById("goldCount"), find = document.getElementById("goldFind");
  var more = document.getElementById("goldMore"), view = document.getElementById("goldView"), stage = document.getElementById("goldStage");
  var STEP = 60, SIDE = 4, extra = window.goldExtra || null, HOME = new URL(".", document.currentScript.src).href, API = new URL("../api/mods/goldmine/", HOME).href;
  var data = null, shown = [], drawn = 0, open = -1, shownAnyway = {}, admin = false, onlyHidden = false, flip = null;

  function el(tag, cls, text) { var e = document.createElement(tag); if (cls) e.className = cls; if (text) e.textContent = text; return e; }
  function pics(m) { return (m.commit ? API : HOME) + "pics/" + m[3]; }
  function sheet(m) { return pics(m) + "_s.webp"; }
  function covered(m) { return m[5] && !shownAnyway[m[0]]; }
  function link(m, kind) { return data.repo + "/" + kind + "/" + (m.commit || data.commit) + "/" + (m[1] + (kind === "tree" ? "" : "/" + m[2])).split("/").map(encodeURIComponent).join("/"); }

  // the sheet behind an element: loaded once, then moved so that one of its pictures is seen
  function Turn(box) { this.box = box; this.at = 0; this.ready = false; this.src = ""; }
  Turn.prototype.load = function (src, then) {
    if (this.src === src) return;
    var self = this, img = new Image();
    this.src = src; this.ready = false;
    img.onload = function () {
      if (self.src !== src) return;
      self.box.style.backgroundImage = "url(" + src + ")";
      self.box.classList.add("is-turning");
      self.ready = true; self.show(self.at);
      if (then) then();
    };
    img.src = src;
  };
  Turn.prototype.show = function (n) {
    var N = data.angles;
    this.at = ((Math.round(n) % N) + N) % N;
    if (this.ready) this.box.style.backgroundPosition = (this.at % SIDE) * 100 / (SIDE - 1) + "% " + Math.floor(this.at / SIDE) * 100 / (SIDE - 1) + "%";
  };

  function cover(m) {
    var c = el("span", "gold-cover");
    c.appendChild(el("b", "", m[5] === 3 ? "New" : "NSFW"));
    c.appendChild(el("span", "", m[5] === 3 ? (m[3] ? "Not checked yet" : "No preview") : m[5] === 2 ? "No preview" : "Covered"));
    return c;
  }

  function card(m, i) {
    var li = el("li"), b = el("button", "gold-card"), pic = el("span", "gold-pic");
    b.type = "button";
    if (covered(m)) pic.appendChild(cover(m));
    else if (m[3]) {
      var img = el("img"), turn = new Turn(pic);
      img.loading = "lazy"; img.decoding = "async"; img.width = 192; img.height = 288; img.alt = "";
      img.src = pics(m) + ".webp";
      pic.appendChild(img);
      // across the card is once round; a finger turns it by moving sideways and still scrolls the page up and down
      pic.addEventListener("pointerenter", function () { turn.load(sheet(m)); });
      pic.addEventListener("pointermove", function (e) {
        var r = pic.getBoundingClientRect();
        turn.show((e.clientX - r.left) / r.width * data.angles);
      });
      pic.addEventListener("pointerleave", function () { turn.show(0); });
    } else { var no = el("span", "gold-cover"); no.appendChild(el("span", "", "No preview")); pic.appendChild(no); }
    b.appendChild(pic);
    b.appendChild(el("span", "gold-label", m[0]));
    b.addEventListener("click", function () { show(i); });
    li.appendChild(b);
    if (extra) extra.card(li, m);
    if (admin) { li.className += " is-admin" + (m.hidden ? " is-off" : ""); li.appendChild(tools(m)); }
    return li;
  }

  // ---- for admins ----

  // what a model is marked as, to change on the running site at once
  function tools(m) {
    var box = el("div", "gold-admin"), say = el("span", "gold-admin-say");
    say.setAttribute("role", "alert");
    function button(text, on, body, why) {
      var b = el("button", "", text);
      b.type = "button"; b.title = why;
      if (on !== null) b.setAttribute("aria-pressed", String(on));
      b.addEventListener("click", function () { mark(m, body, box, say); });
      box.appendChild(b);
      return b;
    }
    if (m[5] === 3) button("OK", null, { nsfw: false }, "New: looked at, and nothing is wrong with it");
    var nsfw = m[5] === 1 || m[5] === 2, b = button("NSFW", nsfw, { nsfw: !nsfw }, nsfw ? "Show it to everybody" : "Grey, until a visitor presses Show it");
    if (nsfw && !m[3]) { b.disabled = true; b.title = "There is no picture of it to show"; }
    button(m.hidden ? "Hidden" : "Hide", !!m.hidden, { hidden: !m.hidden }, m.hidden ? "Put it back on the page" : "Take it off the page and out of the game's Models tab");
    box.appendChild(say);
    return box;
  }
  function mark(m, body, box, say) {
    var off = [].slice.call(box.querySelectorAll("button:not([disabled])"));
    off.forEach(function (b) { b.disabled = true; }); say.textContent = "";
    body.name = m[0];
    fetch(API + "mark", { method: "POST", credentials: "same-origin", headers: { "Content-Type": "application/json", Accept: "application/json" }, body: JSON.stringify(body) })
      .then(function (r) { return r.json().then(function (j) { if (!r.ok) throw new Error(j.message); return j; }); })
      .then(function (j) {
        // the same file under other names changes with it; each card stays where it is, so that a slip can be taken back
        j.models.forEach(function (now) {
          var one = data.models.find(function (x) { return x[0] === now.name; }), i = shown.indexOf(one);
          if (!one) return;
          one[5] = now.cover; one.hidden = now.hidden;
          delete shownAnyway[now.name];
          if (i >= 0 && i < drawn) grid.replaceChild(card(one, i), grid.children[i]);
        });
        listed(); if (view.open && shown[open]) show(open);
      })
      .catch(function (e) { off.forEach(function (b) { b.disabled = false; }); say.textContent = e.message && !(e instanceof TypeError || e instanceof SyntaxError) ? e.message : "The site did not answer. Try again."; });
  }
  function listed() {
    var off = data.models.filter(function (m) { return m.hidden; }).length;
    if (extra) extra.list = data.models.filter(function (m) { return !m.hidden; });
    if (flip) { flip.textContent = "Hidden models (" + off + ")"; flip.setAttribute("aria-pressed", String(onlyHidden)); }
  }
  function forAdmin() {
    admin = true;
    flip = el("button", "gold-flip"); flip.type = "button";
    flip.addEventListener("click", function () { onlyHidden = !onlyHidden; listed(); filter(); });
    count.after(flip);
    listed(); filter();
    if (view.open) { var m = data.models.find(function (x) { return "#" + encodeURIComponent(x[0]) === location.hash; }); if (m && shown.indexOf(m) >= 0) show(shown.indexOf(m)); }
  }

  function draw() {
    var f = document.createDocumentFragment(), end = Math.min(shown.length, drawn + STEP);
    for (; drawn < end; drawn++) f.appendChild(card(shown[drawn], drawn));
    grid.appendChild(f);
  }

  function filter() {
    var words = find.value.toLowerCase().split(/[\s_-]+/).filter(Boolean);
    shown = data.models.filter(function (m) { var n = m[0].toLowerCase().replace(/_dep(?=_|$)/, "_deputy"); return !!m.hidden === onlyHidden && words.every(function (w) { return n.indexOf(w) >= 0; }) && (!extra || extra.keep(m)); });
    drawn = 0; grid.textContent = "";
    if (!shown.length) grid.appendChild(el("li", "gold-none", find.value ? "No model has that name. Try a shorter word." : "No models here yet."));
    count.textContent = shown.length.toLocaleString("en") + (shown.length === 1 ? " model" : " models");
    fill();
  }
  // as many as reach under the screen's foot
  function fill() { while (drawn < shown.length && more.getBoundingClientRect().top < innerHeight + 900) draw(); }

  // ---- one model, large ----
  var big = new Turn(stage), spin = 0;
  function still() { clearInterval(spin); spin = 0; }
  function show(i) {
    var m = shown[i];
    if (!m) return;
    open = i; still();
    stage.textContent = ""; stage.classList.remove("is-turning"); stage.style.backgroundImage = ""; big.src = ""; big.ready = false; big.at = 0;
    document.getElementById("goldName").textContent = m[0];
    document.getElementById("goldFacts").textContent = m[2] + ", " + (m[4] / 1048576).toFixed(1) + " MB";
    document.getElementById("goldGet").href = link(m, "raw");
    document.getElementById("goldFolder").href = link(m, "tree");
    document.getElementById("goldPrev").disabled = i === 0;
    document.getElementById("goldNext").disabled = i === shown.length - 1;
    if (extra) extra.show(m);
    var was = view.querySelector(".gold-admin");
    if (was) was.remove();
    if (admin) document.querySelector(".gold-do").before(tools(m));
    var seen = m[3] && !covered(m);
    document.querySelector(".gold-hint").hidden = !seen;
    if (seen) {
      big.load(sheet(m), function () {
        if (!matchMedia("(prefers-reduced-motion: reduce)").matches) spin = setInterval(function () { big.show(big.at + 1); }, 140);
      });
    } else {
      var c = m[5] ? cover(m) : el("span", "gold-cover");
      if (!m[5]) c.appendChild(el("span", "", "No preview"));
      if (m[5] === 1 || (m[5] === 3 && m[3])) {
        var b = el("button", "btn btn-ghost", "Show it");
        b.type = "button";
        b.addEventListener("click", function () {
          shownAnyway[m[0]] = true;
          grid.replaceChild(card(m, i), grid.children[i]);
          show(i);
        });
        c.appendChild(b);
      }
      stage.appendChild(c);
    }
    history.replaceState(null, "", "#" + encodeURIComponent(m[0]));
    if (!view.open) view.showModal();
  }
  function step(d) { if (open + d >= drawn && drawn < shown.length) draw(); show(open + d); }
  document.getElementById("goldPrev").addEventListener("click", function () { step(-1); });
  document.getElementById("goldNext").addEventListener("click", function () { step(1); });
  document.getElementById("goldClose").addEventListener("click", function () { view.close(); });
  view.addEventListener("click", function (e) { if (e.target === view) view.close(); });
  view.addEventListener("close", function () { still(); history.replaceState(null, "", location.pathname + location.search); });
  var from = null;
  stage.addEventListener("pointerdown", function (e) {
    if (!big.ready || e.target.closest("button")) return;
    still(); from = { x: e.clientX, at: big.at }; stage.setPointerCapture(e.pointerId); e.preventDefault(); stage.focus({ preventScroll: true });
  });
  stage.addEventListener("pointermove", function (e) { if (from) big.show(from.at + (e.clientX - from.x) / 22); });
  stage.addEventListener("pointerup", function () { from = null; });
  stage.addEventListener("pointercancel", function () { from = null; });
  view.addEventListener("keydown", function (e) {
    if (e.key !== "ArrowLeft" && e.key !== "ArrowRight") return;
    still(); big.show(big.at + (e.key === "ArrowRight" ? 1 : -1)); e.preventDefault();
  });

  // the Models tab reads the lists from the server: Cloudflare's human check stands before this folder, and the game's window cannot pass it
  function get(file, options, none, text) {
    if (!extra) return ask(HOME + file, options, none, text);
    return ask(API + file.replace(/\?.*/, ""), options, none, text).catch(function () { return ask(HOME + file, options, none, text); });
  }
  // asked twice more, after one second and after three, before it counts as no answer
  function patient(url, options, wait) {
    function later(e) { if (wait > 3000) throw e; return new Promise(function (done) { setTimeout(done, wait); }).then(function () { return patient(url, options, wait + 2000); }); }
    wait = wait || 1000;
    return fetch(url, options).then(function (r) { return r.status >= 500 && wait <= 3000 ? later() : r; }, later);
  }
  function ask(url, options, none, text) { return patient(url, options).then(function (r) { if (r.status === 404 && none !== undefined) return none; if (!r.ok) throw new Error(r.status); return text ? r.text() : r.json(); }); }
  Promise.all([get("models.json?v=1277"), get("goldmine-marks.json", { cache: "no-cache" }, { marks: {} }),
    get("goldmine-hidden.txt", { cache: "no-cache" }, "", true),
    // without the server the page still has its own list
    fetch(API + "new").then(function (r) { return r.ok ? r.json() : null; }).catch(function () { return null; })]).then(function (got) {
    var marks = got[1].marks, fresh = got[3] && Array.isArray(got[3].models) ? got[3] : { models: [] }, names = {}, hidden = {};
    got[2].split(/\r?\n/).forEach(function (l) { l = l.replace(/^\uFEFF/, "").trim(); if (l && l[0] !== "#") hidden["$" + l.toLowerCase()] = true; });
    data = got[0];
    fresh.models.forEach(function (m) { m.commit = fresh.commit; names["$" + m[0]] = true; });
    // by name, as models.json is: the new ones stand among the others
    data.models = fresh.models.concat(data.models.filter(function (m) { return !names["$" + m[0]]; })).sort(function (a, b) { a = a[0].toLowerCase(); b = b[0].toLowerCase(); return a < b ? -1 : a > b ? 1 : 0; });
    data.models.forEach(function (m) {
      var mark = Object.prototype.hasOwnProperty.call(marks, m[0]) ? marks[m[0]] : "";
      // a model without a picture stays grey, whatever its mark
      if (mark === "none" || (m[5] !== 2 && (mark === "show" || mark === "cover"))) m[5] = { show: 0, cover: 1, none: 2 }[mark];
      m.hidden = mark === "hide" || !!hidden["$" + m[0].toLowerCase()];
    });
    listed();
    if (extra) { extra.refresh = filter; extra.ready(); }
    filter();
    find.addEventListener("input", filter);
    addEventListener("scroll", fill, { passive: true }); addEventListener("resize", fill);
    var want = decodeURIComponent(location.hash.slice(1));
    if (want) { var i = shown.findIndex(function (m) { return m[0] === want; }); if (i >= 0) { while (drawn <= i) draw(); show(i); } }
    if (window.h9account) h9account.me.then(function (me) { if (me && me.signedIn && me.user.role === "admin") forAdmin(); });
  }).catch(function () { 
    var again = document.createElement("button");
    again.type = "button"; again.className = "btn btn-ghost"; again.textContent = "Try again";
    again.addEventListener("click", function () { location.reload(); });
    count.textContent = "The list could not be loaded. ";
    count.append(again);
  });
})();
