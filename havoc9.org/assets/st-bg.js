// The Strategy part's battle pictures take turns behind the text: one fades out to dark, then the next fades in (never two at once).
// The others are named in data-more on the first picture and fetched when the part comes near. Still with reduced motion or data saving.
(() => {
  const img = document.querySelector('.st>img[data-more]'); if (!img) return;
  if (matchMedia('(prefers-reduced-motion: reduce)').matches || (navigator.connection || {}).saveData) return;
  const all = [img.getAttribute('src'), ...img.dataset.more.split(' ')], STAY = 8000, OUT = 1000, IN = 1300;
  let at = 0, seen = false, left = STAY, busy = false;
  new IntersectionObserver(e => { seen = e[e.length - 1].isIntersecting; }, { rootMargin: '200px' }).observe(img.parentElement);
  const show = (on, ms) => { img.style.transition = 'opacity ' + ms + 'ms ease-in-out'; img.style.opacity = on ? 1 : 0; };
  setInterval(async () => {
    if (!seen || document.hidden || busy || (left -= 250) > 0) return;
    busy = true;
    const i = (at + 1) % all.length, next = new Image(); next.src = all[i];
    try { await next.decode(); } catch { left = 60000; busy = false; return; }
    show(false, OUT);
    setTimeout(async () => { img.src = all[i]; try { await img.decode(); } catch { /* it still shows when it can */ } at = i; show(true, IN); left = STAY + IN; busy = false; }, OUT + 60);
  }, 250);
})();
