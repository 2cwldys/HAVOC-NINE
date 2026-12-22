// The site's music, on every page but the web client's: one track, over and over, quietly.
// The button beside the smoke's mutes and unmutes it: remembered in this browser (localStorage "h9music").
// Browsers allow no sound before the visitor's first click or key on the site, so it starts with that; the button shows
// whether it is heard right now. From page to page it goes on where it was (sessionStorage "h9music-t"), and it rests in a
// hidden tab. Nothing is downloaded while it is muted.
(() => {
  const TRACK = new URL("yellowplanetreversed.mp3?v=1", document.currentScript.src).href, VOLUME = 0.3, FADE = 1500;
  const read = (box, key) => { try { return window[box].getItem(key); } catch { return null; } };
  const keep = (box, key, value) => { try { window[box].setItem(key, value); } catch { /* storage refused: it is not remembered */ } };
  const bar = document.querySelector(".nav-inner");
  if (!bar) return;
  const wanted = () => read("localStorage", "h9music") !== "off";
  const button = document.createElement("button");
  let on = wanted(), audio = null, fade = 0;
  const show = () => {
    const heard = !!audio && !audio.paused;
    button.setAttribute("aria-pressed", String(heard)); button.title = heard ? "Mute the music" : "Play the music";
  };
  const save = () => { if (audio && audio.currentTime) keep("sessionStorage", "h9music-t", audio.currentTime.toFixed(2)); };
  function make() {
    audio = new Audio(); audio.loop = true; audio.preload = "auto"; audio.volume = 0; audio.src = TRACK;
    const from = Number(read("sessionStorage", "h9music-t")) || 0;
    if (from) audio.addEventListener("loadedmetadata", () => { if (from < audio.duration) audio.currentTime = from; }, { once: true });
    audio.addEventListener("play", show); audio.addEventListener("pause", show);
  }
  function rise() {
    clearInterval(fade);
    const since = performance.now();
    fade = setInterval(() => {
      const k = Math.min((performance.now() - since) / FADE, 1);
      audio.volume = VOLUME * k;
      if (k === 1) clearInterval(fade);
    }, 50);
  }
  function play() {
    if (!on || document.hidden || (audio && !audio.paused)) return;
    if (!audio) make();
    audio.volume = 0;
    audio.play().then(() => { listen(false); if (on && !document.hidden) rise(); else audio.pause(); }, () => { if (on) listen(true); show(); });
  }
  function rest() { clearInterval(fade); save(); audio?.pause(); show(); }
  // the first click or key anywhere but on the button, which has its own say
  const first = e => { if (!button.contains(e.target)) play(); };
  const listen = yes => ["pointerup", "keydown"].forEach(n => (yes ? addEventListener : removeEventListener)(n, first, true));
  function turn(want, remember) {
    on = want;
    if (remember) keep("localStorage", "h9music", on ? "on" : "off");
    if (on) play(); else { listen(false); rest(); }
  }
  button.type = "button"; button.className = "smoke-toggle music-toggle"; button.setAttribute("aria-label", "Music");
  button.innerHTML = '<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M4 9.5v5h3.5L12 18.5v-13L7.5 9.5H4z"/><path class="waves" d="M15.5 9a4.2 4.2 0 0 1 0 6M18.3 6.2a8.2 8.2 0 0 1 0 11.6"/><path class="slash" d="m16 9.5 5 5m0-5-5 5"/></svg>';
  button.addEventListener("click", () => turn(!audio || audio.paused, true));
  bar.append(button); show();
  document.addEventListener("visibilitychange", () => { if (document.hidden) rest(); else play(); });
  addEventListener("pagehide", rest);
  addEventListener("pageshow", e => { if (e.persisted) turn(wanted(), false); });
  addEventListener("storage", e => { if (e.key === "h9music") turn(e.newValue !== "off", false); });
  play();
})();
