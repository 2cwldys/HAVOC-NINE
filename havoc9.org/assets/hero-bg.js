// The home page's first picture: the crowd, then the game's main menu clips, and round again. Each fades out to the
// page's dark colour before the next one fades in: two are never seen at once.
// A clip is only fetched when its turn is near. Nothing runs with reduced motion, data saving or a slow line, off screen or in a hidden tab.
(() => {
  const hero = document.querySelector('.hero'), crowd = hero && hero.querySelector('.art'), net = navigator.connection || {};
  if (!crowd || matchMedia('(prefers-reduced-motion: reduce)').matches || net.saveData || /2g|3g/.test(net.effectiveType || '')) return;
  const OUT = 1000, IN = 1300, CROWD = 9000, TURN = 9500, names = ['hive', 'cdak', 'hive_fight'];
  const clips = names.map(n => {
    const v = document.createElement('video');
    Object.assign(v, { className: 'art clip', muted: true, loop: true, playsInline: true, preload: 'none', src: 'assets/home/bg-' + n + '.mp4' });
    v.setAttribute('aria-hidden', 'true'); v.tabIndex = -1;
    return v;
  });
  let at = -1, left = CROWD, seen = true, last = 0, asked = false, fading = false;   // at: the clip shown, -1 the crowd
  const load = i => { if (clips[i] && clips[i].preload !== 'auto') { clips[i].preload = 'auto'; clips[i].load(); } };
  const show = (v, on, ms) => { v.style.transition = 'opacity ' + ms + 'ms ease-in-out'; v.style.opacity = on ? 1 : 0; };
  async function next() {
    const old = clips[at] || crowd, i = at + 1, clip = clips[i], now = clip || crowd;
    if (clip) {
      if (clip.readyState < 3) return;                     // not here yet: what is shown stays
      try { clip.currentTime = 0; await clip.play(); } catch { left = 60000; return; }
    }
    fading = true; at = clip ? i : -1; left = (clip ? TURN : CROWD) + OUT;
    show(old, false, OUT);
    setTimeout(() => { if (old !== crowd) old.pause(); show(now, true, IN); }, OUT + 60);
    setTimeout(() => { fading = false; }, OUT + IN + 120);
  }
  function tick() {
    const t = performance.now(), run = seen && !document.hidden, v = clips[at];
    if (v && !fading) { if (run && v.paused) v.play().catch(() => {}); else if (!run && !v.paused) v.pause(); }
    if (run) left -= Math.min(t - last, 1000);
    last = t;
    if (run && left < 7000) load(at + 1);
    if (run && left <= 0 && !fading && !asked) { asked = true; next().finally(() => { asked = false; }); }
  }
  function start() {
    let under = crowd;
    for (const v of clips) { under.after(v); under = v; }
    new IntersectionObserver(e => { seen = e[e.length - 1].isIntersecting; }).observe(hero);
    last = performance.now(); setInterval(tick, 250);
  }
  if (document.readyState === 'complete') start(); else addEventListener('load', start);
})();
