// HAVOC9: THE MODEL GOLDMINE (goldmine/). The player models of The Specialists Archive's ts-model-goldmine, each with a small picture and a
// sheet of it from all round (four by four, 22.5 degrees apart), which is only asked for when somebody turns the model.
//
// models.json (tools/goldmine/encode.py writes it, docs/GOLDMINE.txt): { repo, commit, angles, models: [[name, folder, file, picture, bytes, cover]] }
//   picture  the name of pics/<picture>.webp and pics/<picture>_s.webp; "" there is none
//   cover    0 shown; 1 grey until the visitor asks to see it; 2 grey, and there is no picture (tools/goldmine/cover.mjs sets it)
// goldmine-marks.json (h9web/bin/goldmine.js writes it on the server; no deploy touches it): { marks: { name: "hide" | "none" | "cover" | "show" } },
// on top of those covers
//
// The game's Models tab (mods/models/) shows this same gallery and adds what installs. It sets window.goldExtra before this runs: ready() the
// list is there, keep(m) whether a model is listed, card(li, m) a new card, show(m) the one shown large. This puts list, every model, and
// refresh() into it.
(function () {
  "use strict";
  var grid = document.getElementById("goldGrid"), count = document.getElementById("goldCount"), find = document.getElementById("goldFind");
  var more = document.getElementById("goldMore"), view = document.getElementById("goldView"), stage = document.getElementById("goldStage");
  var STEP = 60, SIDE = 4, extra = window.goldExtra || null, HOME = new URL(".", document.currentScript.src).href;
  var data = null, shown = [], drawn = 0, open = -1, shownAnyway = {};

  function el(tag, cls, text) { var e = document.createElement(tag); if (cls) e.className = cls; if (text) e.textContent = text; return e; }
  function sheet(m) { return HOME + "pics/" + m[3] + "_s.webp"; }
  function covered(m) { return m[5] && !shownAnyway[m[0]]; }
  function link(m, kind) { return data.repo + "/" + kind + "/" + data.commit + "/" + (m[1] + (kind === "tree" ? "" : "/" + m[2])).split("/").map(encodeURIComponent).join("/"); }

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
    c.appendChild(el("b", "", "NSFW"));
    c.appendChild(el("span", "", m[5] === 2 ? "No preview" : "Covered"));
    return c;
  }

  function card(m, i) {
    var li = el("li"), b = el("button", "gold-card"), pic = el("span", "gold-pic");
    b.type = "button";
    if (covered(m)) pic.appendChild(cover(m));
    else if (m[3]) {
      var img = el("img"), turn = new Turn(pic);
      img.loading = "lazy"; img.decoding = "async"; img.width = 192; img.height = 288; img.alt = "";
      img.src = HOME + "pics/" + m[3] + ".webp";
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
    return li;
  }

  function draw() {
    var f = document.createDocumentFragment(), end = Math.min(shown.length, drawn + STEP);
    for (; drawn < end; drawn++) f.appendChild(card(shown[drawn], drawn));
    grid.appendChild(f);
  }

  function filter() {
    var words = find.value.toLowerCase().split(/[\s_-]+/).filter(Boolean);
    shown = data.models.filter(function (m) { var n = m[0].toLowerCase(); return words.every(function (w) { return n.indexOf(w) >= 0; }) && (!extra || extra.keep(m)); });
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
    var seen = m[3] && !covered(m);
    document.querySelector(".gold-hint").hidden = !seen;
    if (seen) {
      big.load(sheet(m), function () {
        if (!matchMedia("(prefers-reduced-motion: reduce)").matches) spin = setInterval(function () { big.show(big.at + 1); }, 140);
      });
    } else {
      var c = m[5] ? cover(m) : el("span", "gold-cover");
      if (!m[5]) c.appendChild(el("span", "", "No preview"));
      if (m[5] === 1) {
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

  function get(file, options, none) { return fetch(HOME + file, options).then(function (r) { if (r.status === 404 && none) return none; if (!r.ok) throw new Error(r.status); return r.json(); }); }
  Promise.all([get("models.json?v=1277"), get("goldmine-marks.json", { cache: "no-cache" }, { marks: {} })]).then(function (both) {
    var marks = both[1].marks;
    data = both[0];
    data.models = data.models.filter(function (m) {
      var mark = Object.prototype.hasOwnProperty.call(marks, m[0]) ? marks[m[0]] : "";
      // a model without a picture stays grey, whatever its mark
      if (mark === "none" || (m[5] !== 2 && (mark === "show" || mark === "cover"))) m[5] = { show: 0, cover: 1, none: 2 }[mark];
      return mark !== "hide";
    });
    if (extra) { extra.list = data.models; extra.refresh = filter; extra.ready(); }
    filter();
    find.addEventListener("input", filter);
    addEventListener("scroll", fill, { passive: true }); addEventListener("resize", fill);
    var want = decodeURIComponent(location.hash.slice(1));
    if (want) { var i = shown.findIndex(function (m) { return m[0] === want; }); if (i >= 0) { while (drawn <= i) draw(); show(i); } }
  }).catch(function () { count.textContent = "The list could not be loaded. Reload the page to try again."; });
})();
