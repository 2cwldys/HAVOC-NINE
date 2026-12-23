// Previews of Strategy's Orbital Lance (docs\STRATEGY.txt 9): the compiled Rustwater drawn by SMAK's drawMap from a soldier's eye and from
// the commander's camera, with the Lance's telegraph and its beams laid over it by the same shapes client.dll draws (reTS cl_dll\
// h9_stfx_calc.h: the ring's radius, the closing ring, the dashes, the beam's width and fade, the flash and the shock ring), so the look can
// be judged before a game. The overlay is an additive painter of soft lines and glows in the camera's own projection (SMAK cameraOf).
//   node export-weapons/strategy/previews/lance/render_lance.mjs [folder]
// Takes export-map/heavy.mjs's lock: the map's drawing is a heavy job.
import { heavyLock } from "../../../../export-map/heavy.mjs";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { constants, setPriority } from "node:os";

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO = join(HERE, "../../../..");
const { GAME, K, M } = await import("../../../../export-map/h9_st_rustwater/lib.mjs");
const P = await import("../../../../export-map/h9_st_rustwater/plan.mjs");
const { cameraOf } = await import("../../../../SMAK/check/maps/draw.mjs");
const OUT = process.argv[2] ?? HERE;
mkdirSync(OUT, { recursive: true });
heavyLock("Orbital Lance previews (Rustwater drawMap)");
try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* default */ }

const bsp = M.readBsp(readFileSync(join(GAME, "ts/maps/h9_st_rustwater.bsp")));
const folders = [join(REPO, "export-map/h9_st_rustwater/out"), join(REPO, "export-weapons/strategy/ts"), join(GAME, "ts"), join(GAME, "valve")].filter(existsSync);

// The strike: on the Foundry Road between Pumpworks (D) and Furnace Nine (E), st_barrage_radius 400, st_barrage_blast 192.
const MARK = [-5600, -8200];
const RADIUS = 400, BLAST = 192, RING = RADIUS + BLAST, WARN = 6.0;
const gz = (x, y) => P.ground(x, y);
const MZ = gz(MARK[0], MARK[1]);

// The beams' pattern, as include\st_lance.inc's St_LanceSpot lays it (seed 5, 7 beams): outer first, spiralling in, the last in the middle.
const COS16 = [1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383, 0, 383, 707, 924];
const SIN16 = [0, 383, 707, 924, 1000, 924, 707, 383, 0, -383, -707, -924, -1000, -924, -707, -383];
function spot(i, n, radius, seed) {
  if (n <= 1 || i >= n - 1) return [0, 0];
  let r = Math.trunc((radius * (n - 1 - i)) / (n - 1));
  const j = ((seed * 31 + i * 17) % 21) - 10;
  r = Math.min(radius, Math.trunc((r * (100 + j)) / 100));
  const a = (i * 7 + seed) % 16;
  return [Math.trunc((r * COS16[a]) / 1000), Math.trunc((r * SIN16[a]) / 1000)];
}
const BEAMS = Array.from({ length: 7 }, (_, i) => { const [dx, dy] = spot(i, 7, RADIUS, 5); const x = MARK[0] + dx, y = MARK[1] + dy; return [x, y, gz(x, y)]; });

// ---- an additive painter in the camera's projection ----
function painter(img, cam) {
  const { width: W, height: H, rgba } = img;
  const proj = (p) => {
    const d = [p[0] - cam.eye[0], p[1] - cam.eye[1], p[2] - cam.eye[2]];
    const z = d[0] * cam.forward[0] + d[1] * cam.forward[1] + d[2] * cam.forward[2];
    if (z < 8) return null;
    const x = d[0] * cam.right[0] + d[1] * cam.right[1] + d[2] * cam.right[2];
    const y = d[0] * cam.up[0] + d[1] * cam.up[1] + d[2] * cam.up[2];
    return [cam.centreX + (cam.focal * x) / z, cam.centreY - (cam.focal * y) / z, z];
  };
  const add = (x, y, c, a) => {
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    const k = (y * W + x) * 4;
    for (let i = 0; i < 3; i++) rgba[k + i] = Math.min(255, rgba[k + i] + c[i] * a);
  };
  const dark = (x, y, a) => {
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    const k = (y * W + x) * 4;
    for (let i = 0; i < 3; i++) rgba[k + i] = rgba[k + i] * (1 - a);
  };
  // a soft line between two screen points, its half width h0 at a and h1 at b, full inside `core` of the width
  const line = (a, b, h0, h1, c, alpha, core = 0.35) => {
    if (!a || !b) return;
    const minx = Math.floor(Math.min(a[0] - h0, b[0] - h1)) - 1, maxx = Math.ceil(Math.max(a[0] + h0, b[0] + h1)) + 1;
    const miny = Math.floor(Math.min(a[1] - h0, b[1] - h1)) - 1, maxy = Math.ceil(Math.max(a[1] + h0, b[1] + h1)) + 1;
    const vx = b[0] - a[0], vy = b[1] - a[1], ll = vx * vx + vy * vy || 1;
    for (let y = Math.max(0, miny); y <= Math.min(H - 1, maxy); y++)
      for (let x = Math.max(0, minx); x <= Math.min(W - 1, maxx); x++) {
        let t = ((x - a[0]) * vx + (y - a[1]) * vy) / ll;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const px = a[0] + vx * t, py = a[1] + vy * t, d = Math.hypot(x - px, y - py), h = h0 + (h1 - h0) * t;
        if (d > h) continue;
        const f = d <= h * core ? 1 : 1 - (d - h * core) / (h * (1 - core));
        add(x, y, c, alpha * f * f);
      }
  };
  // the same soft line, darkening (the dark band under the ring: it reads on bright sand as the game's alpha pass does)
  const shade = (a, b, h0, h1, alpha) => {
    if (!a || !b) return;
    const minx = Math.floor(Math.min(a[0] - h0, b[0] - h1)) - 1, maxx = Math.ceil(Math.max(a[0] + h0, b[0] + h1)) + 1;
    const miny = Math.floor(Math.min(a[1] - h0, b[1] - h1)) - 1, maxy = Math.ceil(Math.max(a[1] + h0, b[1] + h1)) + 1;
    const vx = b[0] - a[0], vy = b[1] - a[1], ll = vx * vx + vy * vy || 1;
    for (let y = Math.max(0, miny); y <= Math.min(H - 1, maxy); y++)
      for (let x = Math.max(0, minx); x <= Math.min(W - 1, maxx); x++) {
        let t = ((x - a[0]) * vx + (y - a[1]) * vy) / ll;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const d = Math.hypot(x - (a[0] + vx * t), y - (a[1] + vy * t)), h = h0 + (h1 - h0) * t;
        if (d <= h) dark(x, y, alpha * (1 - d / h));
      }
  };
  const glow = (p, rpx, c, alpha) => {
    if (!p) return;
    for (let y = Math.max(0, Math.floor(p[1] - rpx)); y <= Math.min(H - 1, Math.ceil(p[1] + rpx)); y++)
      for (let x = Math.max(0, Math.floor(p[0] - rpx)); x <= Math.min(W - 1, Math.ceil(p[0] + rpx)); x++) {
        const d = Math.hypot(x - p[0], y - p[1]) / rpx;
        if (d < 1) add(x, y, c, alpha * (1 - d) * (1 - d));
      }
  };
  const pxOf = (p, units) => { const q = proj(p); return q ? (cam.focal * units) / q[2] : 0; };
  // a ring on the ground: n pieces, each a soft line; dash: the share of each piece lit (1 solid), turn: degrees the dashes have turned
  const ring = (cx, cy, r, c, alpha, widthUnits, dash = 1, turn = 0, n = 96, lift = 6, under = 0) => {
    for (let i = 0; i < n; i++) {
      const a0 = ((i + (turn / 360) * n) * 2 * Math.PI) / n, a1 = a0 + ((2 * Math.PI) / n) * dash;
      const p0 = [cx + Math.cos(a0) * r, cy + Math.sin(a0) * r], p1 = [cx + Math.cos(a1) * r, cy + Math.sin(a1) * r];
      const q0 = proj([p0[0], p0[1], gz(p0[0], p0[1]) + lift]), q1 = proj([p1[0], p1[1], gz(p1[0], p1[1]) + lift]);
      const w0 = pxOf([p0[0], p0[1], gz(p0[0], p0[1])], widthUnits), w1 = pxOf([p1[0], p1[1], gz(p1[0], p1[1])], widthUnits);
      if (under) shade(q0, q1, w0 * 2.2, w1 * 2.2, under);
      line(q0, q1, w0, w1, c, alpha);
    }
  };
  // a faint fill: pixels whose ground point (by ray march toward the ground under the mark) lies inside r
  const disc = (cx, cy, r, c, alpha, z) => {
    for (let y = 0; y < H; y++)
      for (let x = 0; x < W; x++) {
        const dx = (x - cam.centreX) / cam.focal, dy = (cam.centreY - y) / cam.focal;
        const dir = [cam.forward[0] + cam.right[0] * dx + cam.up[0] * dy, cam.forward[1] + cam.right[1] * dx + cam.up[1] * dy, cam.forward[2] + cam.right[2] * dx + cam.up[2] * dy];
        if (dir[2] >= -1e-4) continue;
        const t = (z - cam.eye[2]) / dir[2];
        const gx = cam.eye[0] + dir[0] * t, gy = cam.eye[1] + dir[1] * t, d = Math.hypot(gx - cx, gy - cy) / r;
        if (d < 1) add(x, y, c, alpha * (0.35 + 0.65 * d * d * d));
      }
  };
  const scorch = (p, units) => {
    const q = proj(p), rpx = pxOf(p, units);
    if (!q) return;
    for (let y = Math.max(0, Math.floor(q[1] - rpx)); y <= Math.min(H - 1, Math.ceil(q[1] + rpx)); y++)
      for (let x = Math.max(0, Math.floor(q[0] - rpx)); x <= Math.min(W - 1, Math.ceil(q[0] + rpx)); x++) {
        const dx = (x - q[0]) / rpx, dy = ((y - q[1]) / rpx) * 2.2, d = Math.hypot(dx, dy);
        if (d < 1) dark(x, y, 0.75 * (1 - d * d));
      }
  };
  return { proj, line, shade, glow, ring, disc, scorch, pxOf, W, H };
}

// ONE RED (h9_stfx_calc.h): RING_RED, RING_HOT, BEAM_CORE, BEAM_MID, BEAM_HALO
const RED = [255, 32, 24], HOT = [255, 84, 70], CORE = [255, 72, 58], MID = [235, 22, 14], HALO = [170, 4, 2];

// The telegraph at t seconds of WARN (h9_stfx_calc.h: TelegraphRing, ClosingRadius, DashTurn)
function telegraph(pt, t) {
  const left = WARN - t, pulse = 0.65 + 0.35 * Math.abs(Math.sin(t * Math.PI * (t > WARN - 2 ? 4 : 2)));
  pt.disc(MARK[0], MARK[1], RING, RED, 0.10 * pulse, MZ + 4);
  pt.ring(MARK[0], MARK[1], RING, RED, 0.45, 26, 1, 0, 96, 6, 0.5);   // the dark band and the soft edge
  pt.ring(MARK[0], MARK[1], RING, HOT, 0.95 * pulse, 8);     // the bright line
  pt.ring(MARK[0], MARK[1], RING * 0.82, RED, 0.85, 10, 0.5, t * 24, 24, 6, 0.35); // the turning dashes inside it
  // the sweep: a line from the middle to the ring, turning once a second and a half
  const sw = (t / 1.5) * 2 * Math.PI, se = [MARK[0] + Math.cos(sw) * RING, MARK[1] + Math.sin(sw) * RING];
  pt.line(pt.proj([MARK[0], MARK[1], MZ + 6]), pt.proj([se[0], se[1], gz(se[0], se[1]) + 6]), pt.pxOf([MARK[0], MARK[1], MZ], 8), pt.pxOf([se[0], se[1], MZ], 8), RED, 0.6);
  const closing = RING * (1 + 0.9 * (left / WARN));
  pt.ring(MARK[0], MARK[1], closing, RED, 0.45, 12, 0.3, -t * 40, 48);
  // the chevrons at the four quarters, pointing out
  for (let k = 0; k < 4; k++) {
    const a = (k * Math.PI) / 2 + t * 0.4, r0 = RING + 50, r1 = RING + 130;
    for (const s of [-1, 1]) {
      const b = a + s * 0.07;
      const p0 = [MARK[0] + Math.cos(a) * r1, MARK[1] + Math.sin(a) * r1], p1 = [MARK[0] + Math.cos(b) * r0, MARK[1] + Math.sin(b) * r0];
      pt.line(pt.proj([p0[0], p0[1], gz(p0[0], p0[1]) + 8]), pt.proj([p1[0], p1[1], gz(p1[0], p1[1]) + 8]), 3, 3, RED, 0.9);
    }
  }
  // the targeting beam: thin, red, from the sky to the point, and its dot
  const foot = [MARK[0], MARK[1], MZ + 2], top = [MARK[0], MARK[1], MZ + 5200];
  pt.line(pt.proj(foot), pt.proj(top), pt.pxOf(foot, 22), pt.pxOf(top, 22), RED, 0.35);
  pt.line(pt.proj(foot), pt.proj(top), pt.pxOf(foot, 6), pt.pxOf(top, 6), HOT, 0.9);
  pt.glow(pt.proj(foot), pt.pxOf(foot, 120), RED, 0.9 * pulse);
}

// The beams at t seconds after the first (st_barrage_spread 3: one every 0.43 s, the last at 3.0)
function strike(pt, t) {
  const at = (i) => (i < 6 ? (i * 3.0) / 7 : 3.0);
  for (let i = 0; i < 7; i++) if (t - at(i) > 0.9) pt.scorch([BEAMS[i][0], BEAMS[i][1], BEAMS[i][2] + 1], BLAST * 0.55);
  pt.ring(MARK[0], MARK[1], RING, RED, 0.35, 7);
  for (let i = 0; i < 7; i++) {
    const age = t - at(i);
    if (age < 0) continue;
    const [x, y, z] = BEAMS[i];
    const foot = [x, y, z], top = [x, y, z + 6000];
    // h9_stfx_calc.h BeamShape: in 0.12 s it falls from the sky, full for 0.25 s, then narrows and fades by 0.9 s
    const fall = Math.min(1, age / 0.12), fade = age < 0.37 ? 1 : Math.max(0, 1 - (age - 0.37) / 0.53);
    if (fade > 0) {
      const head = [x, y, z + 6000 * (1 - fall)];
      const w = 0.55 + 0.45 * fade;
      pt.line(pt.proj(head), pt.proj(top), pt.pxOf(head, 150 * w), pt.pxOf(top, 150 * w), HALO, 0.38 * fade, 0.1);
      pt.line(pt.proj(head), pt.proj(top), pt.pxOf(head, 46 * w), pt.pxOf(top, 46 * w), MID, 0.88 * fade, 0.2);
      pt.line(pt.proj(head), pt.proj(top), pt.pxOf(head, 16 * w), pt.pxOf(top, 16 * w), CORE, fade, 0.5);
    }
    if (fall >= 1) {
      // the flash and the shock ring (ShockRadius: out to 1.3 blast in 0.5 s)
      const fl = Math.max(0, 1 - age / 0.6);
      pt.glow(pt.proj([x, y, z + 30]), pt.pxOf(foot, 380), RED, 0.95 * fl);
      pt.glow(pt.proj([x, y, z + 30]), pt.pxOf(foot, 140), CORE, fl);
      if (age < 0.6) pt.ring(x, y, BLAST * 1.3 * Math.min(1, age / 0.5), HOT, 0.8 * (1 - age / 0.6), 18, 1, 0, 48);
      const ember = Math.max(0, 1 - age / 3.0);
      pt.glow(pt.proj([x, y, z + 6]), pt.pxOf(foot, 110), HALO, 0.5 * ember);
    }
  }
}

function banner(img, text, sub) {
  // the HUD's warning band (h9_stfx.cpp DrawWarning): a red band at the top third with the dot font; here plain blocks for its place
  const { width: W, rgba } = img;
  const y0 = Math.round(img.height * 0.18), h = 54;
  for (let y = y0; y < y0 + h; y++)
    for (let x = Math.round(W * 0.28); x < Math.round(W * 0.72); x++) {
      const k = (y * W + x) * 4;
      rgba[k] = rgba[k] * 0.35 + 120 * 0.65; rgba[k + 1] *= 0.3; rgba[k + 2] *= 0.3;
    }
  dotText(img, W / 2, y0 + 18, text, 3, [255, 190, 184]);
  dotText(img, W / 2, y0 + 41, sub, 2, HOT);
}

// the race HUD's 5x7 dot font (reTS cl_dll\h9_racehud_draw.h), the letters this preview needs
const FONT = {
  A: [14, 17, 17, 31, 17, 17, 17], B: [30, 17, 17, 30, 17, 17, 30], C: [14, 17, 16, 16, 16, 17, 14], D: [30, 17, 17, 17, 17, 17, 30], E: [31, 16, 16, 30, 16, 16, 31],
  F: [31, 16, 16, 30, 16, 16, 16], G: [14, 17, 16, 23, 17, 17, 15], H: [17, 17, 17, 31, 17, 17, 17], I: [14, 4, 4, 4, 4, 4, 14], K: [17, 18, 20, 24, 20, 18, 17],
  L: [16, 16, 16, 16, 16, 16, 31], M: [17, 27, 21, 21, 17, 17, 17], N: [17, 25, 21, 19, 17, 17, 17], O: [14, 17, 17, 17, 17, 17, 14], P: [30, 17, 17, 30, 16, 16, 16],
  R: [30, 17, 17, 30, 20, 18, 17], S: [15, 16, 16, 14, 1, 1, 30], T: [31, 4, 4, 4, 4, 4, 4], U: [17, 17, 17, 17, 17, 17, 14], V: [17, 17, 17, 17, 17, 10, 4],
  W: [17, 17, 17, 21, 21, 21, 10], Y: [17, 17, 10, 4, 4, 4, 4], " ": [0, 0, 0, 0, 0, 0, 0], ".": [0, 0, 0, 0, 0, 12, 12], ":": [0, 12, 12, 0, 12, 12, 0],
  0: [14, 17, 19, 21, 25, 17, 14], 1: [4, 12, 4, 4, 4, 4, 14], 2: [14, 17, 1, 2, 4, 8, 31], 3: [31, 2, 4, 2, 1, 17, 14], 4: [2, 6, 10, 18, 31, 2, 2], 5: [31, 16, 30, 1, 1, 17, 14],
  6: [6, 8, 16, 30, 17, 17, 14], 7: [31, 1, 2, 4, 8, 8, 8], 8: [14, 17, 17, 14, 17, 17, 14], 9: [14, 17, 17, 15, 1, 2, 12], "-": [0, 0, 0, 31, 0, 0, 0],
};
function dotText(img, cx, cy, s, sc, c) {
  const { width: W, rgba } = img, w = s.length * 6 * sc - sc;
  let x0 = Math.round(cx - w / 2);
  const y0 = Math.round(cy - (7 * sc) / 2);
  for (const ch of s) {
    const g = FONT[ch] ?? FONT[" "];
    for (let r = 0; r < 7; r++) for (let col = 0; col < 5; col++) if (g[r] & (16 >> col))
      for (let yy = 0; yy < sc; yy++) for (let xx = 0; xx < sc; xx++) {
        const x = x0 + col * sc + xx, y = y0 + r * sc + yy, k = (y * W + x) * 4;
        if (x >= 0 && y >= 0 && x < W && y < img.height) { rgba[k] = c[0]; rgba[k + 1] = c[1]; rgba[k + 2] = c[2]; }
      }
    x0 += 6 * sc;
  }
}

const SHOTS = [
  // a soldier on the road south of the ring, looking up it: the telegraph, then the strike
  { name: "01_telegraph_soldier", from: [MARK[0] - 700, MARK[1] - 1700, MZ + 150], to: [MARK[0], MARK[1], MZ + 260], fov: 85, draw: (pt, img) => { telegraph(pt, 3.2); banner(img, "ORBITAL STRIKE  2.8", "LEAVE THE RED RING"); } },
  { name: "02_strike_soldier", from: [MARK[0] - 700, MARK[1] - 1700, MZ + 150], to: [MARK[0], MARK[1], MZ + 420], fov: 85, draw: (pt) => strike(pt, 1.38) },
  { name: "03_strike_final_beam", from: [MARK[0] - 700, MARK[1] - 1700, MZ + 150], to: [MARK[0], MARK[1], MZ + 420], fov: 85, draw: (pt) => strike(pt, 3.08) },
  // the commander's camera (60 degrees down, 3200 away): the telegraph, then the strike half done
  { name: "04_telegraph_commander", from: [MARK[0], MARK[1] - 1100, MZ + 1900], to: [MARK[0], MARK[1], MZ], fov: 90, draw: (pt) => telegraph(pt, 4.6) },
  { name: "05_strike_commander", from: [MARK[0], MARK[1] - 1100, MZ + 1900], to: [MARK[0], MARK[1], MZ], fov: 90, draw: (pt) => strike(pt, 1.9) },
];

for (const s of SHOTS) {
  const t0 = Date.now();
  const img = M.drawMap(bsp, { from: s.from, to: s.to, fov: s.fov, width: 1280, height: 720, brightness: 1.6, folders, entities: "game", labels: false });
  const cam = cameraOf({ from: s.from, to: s.to, fov: s.fov }, img.width, img.height);
  s.draw(painter(img, cam), img);
  const file = join(OUT, `${s.name}_1280x720.png`);
  writeFileSync(file, K.png(img.width, img.height, img.rgba));
  console.log(`${file}  ${((Date.now() - t0) / 1000).toFixed(1)} s`);
}
