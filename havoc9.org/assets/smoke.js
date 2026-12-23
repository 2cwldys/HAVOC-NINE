// Every page but the web client's: thin orange smoke behind the reading. It is always there as a faint haze, swells and settles again by itself, and
// moves with the page: it scrolls at half the page's speed, and scrolling stirs it. The mouse pushes it aside and leaves a swirl
// that closes again (the last WAKES places it passed, each for WAKE_LIFE seconds).
// On the home page it takes on the purple light of the head's lenses where it passes them.
// Elsewhere it adds at most BASE + SWELL of the brand orange to the picture (screen blend), so every text stays well readable.
// Drawn small and scaled up; it rests in a hidden tab, is a still haze for people who ask for less motion, and goes away by
// itself on a PC that can't keep up. Without WebGL there is none.
// The button at the top right turns it off and on: remembered in this browser (localStorage "h9smoke"), in every open tab at once.
// From page to page it goes on where it was (sessionStorage "h9smoke-t").
(() => {
  const BASE = 0.042, SWELL = 0.026, FPS = 30, SCALE = 6, PARALLAX = 0.5, WAKES = 10, WAKE_LIFE = 2.8;
  const calm = matchMedia("(prefers-reduced-motion: reduce)");
  const read = (box, key) => { try { return window[box].getItem(key); } catch { return null; } };
  const keep = (box, key, value) => { try { window[box].setItem(key, value); } catch { /* storage refused: it is not remembered */ } };
  const canvas = document.createElement("canvas");
  canvas.setAttribute("aria-hidden", "true");
  canvas.style.cssText = "position:fixed;inset:0;width:100%;height:100%;pointer-events:none;z-index:50;mix-blend-mode:screen;opacity:0;transition:opacity 1s";
  const gl = canvas.getContext("webgl", { alpha: false, antialias: false, depth: false, powerPreference: "low-power" });
  if (!gl) return;
  const shader = (type, src) => { const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s); return s; };
  const prog = gl.createProgram();
  gl.attachShader(prog, shader(gl.VERTEX_SHADER, "attribute vec2 p;void main(){gl_Position=vec4(p,0.,1.);}"));
  gl.attachShader(prog, shader(gl.FRAGMENT_SHADER, `precision highp float;
uniform vec2 size;uniform vec4 wake[10],lens;uniform float glow;uniform float force[10];uniform float t,scroll,stir,swell,base,more;
float hash(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*f*(f*(f*6.-15.)+10.);
return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){float v=0.,a=.5;for(int i=0;i<5;i++){v+=a*noise(p);p=mat2(1.6,1.2,-1.2,1.6)*p+7.1;a*=.5;}return v;}
void main(){
vec2 uv=gl_FragCoord.xy/size.y;
vec2 push=vec2(0.);float lit=0.;
for(int i=0;i<10;i++){vec2 a=uv-wake[i].xy;float g=exp(-dot(a,a)*42.)*force[i];
push+=(wake[i].zw+vec2(-a.y,a.x)*2.6*(wake[i].z>0.?1.:-1.))*g;lit+=g;}
vec2 p=uv*1.7+vec2(11.3,4.7)-push;
p.y-=scroll*1.7+t*.045;p.x-=t*.018;
vec2 q=vec2(fbm(p+t*.035+stir),fbm(p+vec2(5.2,1.3)-t*.03));
vec2 r=vec2(fbm(p+2.*q+vec2(1.7,9.2)+t*.03),fbm(p+2.*q+vec2(8.3,2.8)-t*.035-stir));
float n=fbm(p+2.2*r);
float d=smoothstep(mix(.40,.35,swell),.90,n);
d*=.75+.5*q.y;d+=min(lit,1.)*.45*smoothstep(.25,.7,n);
float k=clamp(d*1.35,0.,1.)*(base+more*swell);
vec3 c=mix(vec3(1.,.26,.04),vec3(1.,.44,.14),smoothstep(.35,.75,r.x));
vec2 e1=uv-lens.xy,e2=uv-lens.zw;
float near=exp(-dot(e1,e1)*38.)+exp(-dot(e2,e2)*38.);
float veil=smoothstep(.30,.72,n)*.8+.12+min(lit,1.)*.3;
c=c*k+vec3(.46,.12,1.)*near*veil*glow;
gl_FragColor=vec4(c+(hash(gl_FragCoord.xy+fract(t))-.5)/255.,1.);}`));
  gl.linkProgram(prog);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) return;
  gl.useProgram(prog);
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
  const at = gl.getAttribLocation(prog, "p");
  gl.enableVertexAttribArray(at); gl.vertexAttribPointer(at, 2, gl.FLOAT, false, 0, 0);
  const u = Object.fromEntries(["size", "t", "scroll", "stir", "swell", "base", "more", "wake", "force", "lens", "glow"].map(n => [n, gl.getUniformLocation(prog, n)]));
  gl.uniform1f(u.base, BASE); gl.uniform1f(u.more, SWELL);
  let t = Number(read("sessionStorage", "h9smoke-t")) || 0, on = read("localStorage", "h9smoke") !== "off", last = 0, drawn = 0, seenY = scrollY, stir = 0, slow = 0, frame = 0, over = false;
  const trail = [], wake = new Float32Array(WAKES * 4), force = new Float32Array(WAKES);
  let mouse = null;
  const size = () => {
    canvas.width = Math.max(64, Math.ceil(innerWidth / SCALE)); canvas.height = Math.max(64, Math.ceil(innerHeight / SCALE));
    gl.viewport(0, 0, canvas.width, canvas.height); gl.uniform2f(u.size, canvas.width, canvas.height); drawn = 0;
  };
  const end = () => { over = true; cancelAnimationFrame(frame); canvas.remove(); button?.remove(); };
  // the mouse's way, in window heights from the bottom left: a new place each time it has gone a little further
  addEventListener("pointermove", e => {
    if (e.pointerType !== "mouse" || calm.matches) return;
    const x = e.clientX / innerHeight, y = 1 - e.clientY / innerHeight;
    if (!mouse) { mouse = { x, y }; return; }
    const dx = x - mouse.x, dy = y - mouse.y, far = Math.hypot(dx, dy);
    if (far < .035) return;
    const k = Math.min(far, .16) / far * 1.5;
    trail.unshift({ x, y, vx: dx * k, vy: dy * k, born: t }); trail.length = Math.min(trail.length, WAKES);
    mouse = { x, y };
  }, { passive: true });
  document.documentElement.addEventListener("pointerleave", () => { mouse = null; });
  function wakes() {
    force.fill(0);
    trail.forEach((w, i) => {
      const age = (t - w.born) / WAKE_LIFE;
      if (age >= 1) return;
      const rise = Math.min(age / .07, 1);
      force[i] = rise * rise * (3 - 2 * rise) * (1 - age) * (1 - age);
      wake.set([w.x, w.y, w.vx, w.vy], i * 4);
    });
    gl.uniform4fv(u.wake, wake); gl.uniform1fv(u.force, force);
  }
  function draw(now) {
    if (over || !on || document.hidden) return;
    frame = requestAnimationFrame(draw);
    const dt = last ? Math.min((now - last) / 1000, .1) : 0;
    // a PC that keeps falling under 20 pictures a second loses the smoke rather than its scrolling
    slow = last && now - last > 50 ? slow + 1 : Math.max(0, slow - .25);
    last = now;
    if (slow > 60) { slow = 0; return turn(false, false); }
    if (!calm.matches) t += dt;
    const moved = Math.abs(scrollY - seenY) > .5;
    if (!moved && drawn && (calm.matches || now - drawn < 1000 / FPS - 4)) return;
    if (!calm.matches) stir += Math.max(-.02, Math.min(.02, (scrollY - seenY) / innerHeight * .12));
    seenY = scrollY; drawn = now;
    // two slow beats of different length: a swell every 15 to 25 seconds, never quite the same
    const s = .5 + .28 * Math.sin(t * .33 - 1.2) + .22 * Math.sin(t * .21 + .6);
    gl.uniform1f(u.t, t); gl.uniform1f(u.scroll, seenY * PARALLAX / innerHeight); gl.uniform1f(u.stir, stir);
    gl.uniform1f(u.swell, calm.matches ? .3 : s * s * (3 - 2 * s));
    wakes();
    // on the home page: the smoke before the head's lenses takes on their purple light (assets/helm.js)
    const eye = window.h9lens, at = eye && eye.at, h = innerHeight;
    gl.uniform1f(u.glow, eye ? .24 * eye.lit : 0);
    if (eye) gl.uniform4f(u.lens, at[0][0] / h, 1 - at[0][1] / h, at[1][0] / h, 1 - at[1][1] / h);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
  const go = () => { if (!over && on && !document.hidden) { last = 0; cancelAnimationFrame(frame); frame = requestAnimationFrame(draw); } };
  // the button, at the right end of the header (none on a page without one)
  const bar = document.querySelector(".nav-inner"), button = bar && document.createElement("button");
  function turn(want, remember) {
    on = want;
    if (remember) keep("localStorage", "h9smoke", on ? "on" : "off");
    canvas.style.opacity = on ? 1 : 0;
    if (button) { button.setAttribute("aria-pressed", String(on)); button.title = on ? "Turn the smoke off" : "Turn the smoke on"; }
    go();
  }
  if (button) {
    button.type = "button"; button.className = "smoke-toggle"; button.setAttribute("aria-label", "Smoke");
    button.innerHTML = '<svg viewBox="0 0 24 24" width="22" height="22" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><path d="M4 9h9.5a2.7 2.7 0 1 0-2.6-3.5M3 13h15a2.8 2.8 0 1 1-2.7 3.6M5 17h5.5a2.2 2.2 0 1 1-2.1 2.8"/><path class="slash" d="M4 21 20 3"/></svg>';
    button.addEventListener("click", () => turn(!on, true));
    bar.append(button);
  }
  canvas.addEventListener("webglcontextlost", end);
  document.addEventListener("visibilitychange", go);
  addEventListener("pageshow", e => { if (e.persisted) turn(read("localStorage", "h9smoke") !== "off", false); });
  addEventListener("pagehide", () => keep("sessionStorage", "h9smoke-t", t.toFixed(2)));
  addEventListener("h9:shelve", () => keep("sessionStorage", "h9smoke-t", t.toFixed(2))); // music.js shows the next page over this one
  addEventListener("storage", e => { if (e.key === "h9smoke") turn(e.newValue !== "off", false); });
  addEventListener("resize", () => { size(); go(); });
  document.body.append(canvas); size();
  requestAnimationFrame(() => turn(on, false));
})();
