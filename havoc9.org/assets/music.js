// The site's music, on every page but the web client's: one track, over and over, quietly.
// The button beside the smoke's mutes and unmutes it: remembered in this browser (localStorage "h9music").
// It is on from the start, but browsers allow no sound before the visitor's first click or key on the site, so it is heard
// from then on. From page to page it goes on where it was (sessionStorage "h9music-t"), at once and without the slow fade in; it rests in a
// hidden tab. Nothing is downloaded while it is muted.
(() => {
  const TRACK = new URL("yellowplanetreversed.mp3?v=1", document.currentScript.src).href, VOLUME = 0.6, FADE = 1500, BACK = 150, QUIET = 0.01; // never 0: Firefox starts a silent track without a click and stops it once it is heard
  const START = 18; // seconds: the reversed track begins with a fade out, nearly silent until here; it starts and starts over here
  const read = (box, key) => { try { return window[box].getItem(key); } catch { return null; } };
  const keep = (box, key, value) => { try { window[box].setItem(key, value); } catch { /* storage refused: it is not remembered */ } };
  const bar = document.querySelector(".nav-inner");
  if (!bar) return;
  const wanted = () => read("localStorage", "h9music") !== "off";
  const button = document.createElement("button");
  let on = wanted(), audio = null, fade = 0, slow = !read("sessionStorage", "h9music-t");
  const playing = () => !!audio && !audio.paused;
  const show = () => {
    button.setAttribute("aria-pressed", String(on)); button.title = on ? (playing() ? "Mute the music" : "The music starts with your first click") : "Play the music";
  };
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
  button.type = "button"; button.className = "smoke-toggle music-toggle"; button.setAttribute("aria-label", "Music");
  button.innerHTML = '<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 9.5v5h3.5L12 18.5v-13L7.5 9.5H4z"/><path class="waves" d="M15.5 9a4.2 4.2 0 0 1 0 6M18.3 6.2a8.2 8.2 0 0 1 0 11.6"/><path class="slash" d="m16 9.5 5 5m0-5-5 5"/></svg>';
  button.addEventListener("click", () => turn(!on || !playing(), true));
  bar.append(button); show();
  document.addEventListener("visibilitychange", () => { if (document.hidden) rest(); else play(); });
  addEventListener("pagehide", rest);
  addEventListener("pageshow", e => { if (e.persisted) turn(wanted(), false); });
  addEventListener("storage", e => { if (e.key === "h9music") turn(e.newValue !== "off", false); });
  play();
})();
