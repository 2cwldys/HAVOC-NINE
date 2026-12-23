// The lenses of the head beside the name: how brightly they glow (--lit) and where their bright spot sits (--gx, --gy).
// They breathe slowly, flicker now and then, look towards the mouse and flare up as it stirs the smoke near them.
// assets/smoke.js reads window.h9lens = { at: [[x, y], [x, y]] in window pixels, lit } and lights the smoke before them.
(() => {
  const helm = document.querySelector('.helm'); if (!helm) return;
  const calm = matchMedia('(prefers-reduced-motion: reduce)'), css = getComputedStyle(helm);
  const part = n => parseFloat(css.getPropertyValue(n)) / 100, eyes = [[part('--lx'), part('--ly')], [part('--rx'), part('--ry')]];
  let seen = true, last = 0, gx = -3, gy = -2, heat = 0, mouse = null, blink = 5, frame = 0, ran = 0;
  const place = () => { const r = helm.getBoundingClientRect(); return { r, at: eyes.map(([x, y]) => [r.left + x * r.width, r.top + y * r.height]) }; };
  addEventListener('pointermove', e => {
    if (e.pointerType === 'touch') return;
    if (performance.now() - ran > 400) go();                // the picture loop stood still: start it again
    if (mouse) { const { r } = place(), far = Math.hypot(e.clientX - r.left - r.width / 2, e.clientY - r.top - r.height / 2) / r.height;
      heat = Math.min(1, heat + Math.hypot(e.clientX - mouse.x, e.clientY - mouse.y) / 260 * Math.max(0, 1.5 - far)); }
    mouse = { x: e.clientX, y: e.clientY };
  }, { passive: true });
  document.documentElement.addEventListener('pointerleave', () => { mouse = null; });
  function draw(now) {
    if (!seen || document.hidden) { frame = 0; window.h9lens = null; return; }
    frame = requestAnimationFrame(draw);
    ran = performance.now();
    if (now < last) last = now;
    if (now - last < 30) return;
    const dt = Math.min((now - last) / 1000, .1), t = now / 1000, { r, at } = place(); last = now;
    let tx = Math.sin(t * .5) * 3.5, ty = Math.sin(t * .37 + 1) * 1.6;
    if (mouse) { const dx = mouse.x - r.left - r.width * .49, dy = mouse.y - r.top - r.height * .52, d = Math.hypot(dx, dy) || 1, k = Math.min(1, d / r.width); tx = dx / d * 5 * k; ty = dy / d * 3 * k; }
    gx += (tx - gx) * Math.min(1, dt * 5); gy += (ty - gy) * Math.min(1, dt * 5);
    heat *= Math.exp(-dt * 1.3); blink -= dt;
    if (blink < -.45) blink = 6 + Math.random() * 8;
    const drop = blink < 0 ? .55 * Math.abs(Math.sin(blink * 21)) : 0;
    const lit = Math.max(.25, Math.min(1, .72 + .16 * Math.sin(t * 1.5) + .3 * heat) - drop);
    helm.style.setProperty('--lit', lit.toFixed(3)); helm.style.setProperty('--gx', gx.toFixed(2) + '%'); helm.style.setProperty('--gy', gy.toFixed(2) + '%');
    window.h9lens = { at, lit: lit + heat * .5 };
  }
  const go = () => { if (calm.matches) { window.h9lens = { get at() { return place().at; }, lit: .7 }; return; } if (!seen || document.hidden) return;
    // always a fresh start: a browser may drop the picture that was asked for while the window was away (alt-tab)
    cancelAnimationFrame(frame); ran = last = performance.now(); frame = requestAnimationFrame(draw); };
  new IntersectionObserver(e => { seen = e[e.length - 1].isIntersecting; go(); }).observe(helm);
  document.addEventListener('visibilitychange', go);
  addEventListener('focus', go); addEventListener('pageshow', go); go();
})();
