// The transporter pad's own textures, in the violet of the adventure gate and ARP_H9Beam's light: drawn here, put in h9ship.wad by mkwad.mjs.
//   h9_padtop     the pad's top: dark metal, grooves, spokes, a glowing ring and a lit middle
//   h9_padhalo    the emitter over it, in the ceiling: the same rings, brighter
//   h9_padglow    the light in the air over the pad and under the emitter (drawn additive): bright in the middle, fading out
//   h9_padrim     the glowing band round the pad's edge
//   h9_padscreen  the console's screen: a frame, the pad drawn in it, lines of a readout
// The round ones are drawn with their middle at the picture's corners, so that at scale 0.75 (96 units a tile) a pad whose middle is on a
// multiple of 96, in x and y, has the middle of the picture in its own.

const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const smooth = (e0, e1, x) => { const t = clamp((x - e0) / (e1 - e0)); return t * t * (3 - 2 * t); };
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
// a little grain that tiles: a hash of the pixel
const grain = (x, y, seed = 1) => { const s = Math.sin(x * 127.1 + y * 311.7 + seed * 74.7) * 43758.5453; return s - Math.floor(s); };

const VIOLET = [176, 92, 255], DEEP = [92, 40, 170], WHITE = [236, 214, 255];
const METAL = [34, 32, 44], DARK = [16, 14, 22];

function picture(width, height, paint) {
  const rgba = new Uint8Array(width * height * 4);
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const [r, g, b, a = 255] = paint(x + 0.5, y + 0.5);
      const i = (y * width + x) * 4;
      rgba[i] = clamp(Math.round(r), 0, 255); rgba[i + 1] = clamp(Math.round(g), 0, 255); rgba[i + 2] = clamp(Math.round(b), 0, 255); rgba[i + 3] = a;
    }
  return { width, height, rgba };
}

// distance and angle from the nearest corner, the picture wrapped round
function polar(x, y, size) {
  const dx = x < size / 2 ? x : x - size, dy = y < size / 2 ? y : y - size;
  return [Math.hypot(dx, dy), Math.atan2(dy, dx)];
}

// a thin ring at radius r, w wide: 1 on it, 0 away from it
const ring = (d, r, w) => 1 - smooth(w * 0.5, w * 0.5 + 1.2, Math.abs(d - r));

function rings(size, bright) {
  return picture(size, size, (x, y) => {
    const [d, a] = polar(x, y, size), n = grain(x, y, bright ? 3 : 1);
    let c = mix(METAL, DARK, smooth(40, 64, d) * 0.6);
    c = c.map((v) => v * (0.9 + n * 0.2));
    // eight spokes between the middle and the edge
    const spoke = Math.abs(Math.sin(a * 4)) < 0.06 && d > 14 && d < 60;
    if (spoke) c = mix(c, DARK, 0.8);
    // grooves
    for (const r of [14, 30, 52, 61]) c = mix(c, DARK, ring(d, r, 1.6) * 0.9);
    // the glowing rings and the lit middle
    const glow = Math.max(ring(d, 40, bright ? 5 : 4), ring(d, 22, 2) * 0.7, 1 - smooth(6, 11, d));
    const hot = 1 - smooth(0, 7, d);
    c = mix(c, VIOLET, glow * (bright ? 1 : 0.9));
    c = mix(c, WHITE, (hot + ring(d, 40, 1.2) * 0.6) * (bright ? 0.9 : 0.6));
    // a soft violet wash, stronger on the emitter
    c = mix(c, DEEP, (1 - smooth(0, 62, d)) * (bright ? 0.35 : 0.18));
    return c;
  });
}

const glow = () => picture(128, 128, (x, y) => {
  const [d] = polar(x, y, 128), n = grain(x, y, 5);
  const t = 1 - smooth(4, 62, d);
  return mix([0, 0, 0], mix(DEEP, WHITE, t * t * 0.5), t * (0.85 + n * 0.15));
});

const rim = () => picture(64, 16, (x, y) => {
  const band = 1 - smooth(3, 7, Math.abs(y - 8)), seg = (Math.floor(x) % 16) < 2;
  let c = mix(DEEP, VIOLET, 0.6 + band * 0.4);
  c = mix(c, WHITE, (1 - smooth(0, 1.6, Math.abs(y - 8))) * 0.7);
  if (seg) c = mix(c, DARK, 0.75);
  return c;
});

const screen = () => picture(128, 96, (x, y) => {
  const n = grain(x, y, 9);
  let c = mix([20, 12, 34], [30, 18, 52], y / 96).map((v) => v * (0.92 + n * 0.12));
  // the frame
  const edge = Math.min(x, y, 128 - x, 96 - y);
  if (edge < 3) return mix(METAL, DARK, 0.3);
  if (edge < 5) c = mix(c, VIOLET, 0.6);
  // a header bar
  if (y > 8 && y < 16 && x > 8 && x < 120) c = mix(c, VIOLET, x < 60 ? 0.85 : 0.35);
  // the pad, drawn: rings on the left
  const d = Math.hypot(x - 38, y - 54);
  c = mix(c, VIOLET, Math.max(ring(d, 22, 2.5), ring(d, 13, 1.6) * 0.8, 1 - smooth(3, 6, d)));
  c = mix(c, WHITE, (1 - smooth(0, 3, d)) * 0.8);
  // lines of a readout on the right
  for (const [row, len] of [[28, 44], [38, 30], [48, 50], [58, 24], [68, 40], [78, 34]])
    if (Math.abs(y - row) < 2 && x > 70 && x < 70 + len) c = mix(c, row === 48 ? WHITE : VIOLET, row === 48 ? 0.7 : 0.55);
  // scan lines
  if (Math.floor(y) % 3 === 0) c = c.map((v) => v * 0.88);
  return c;
});

/** The pad's textures, for writeWad: [{ name, image: { width, height, rgba } }]. */
export function padTextures() {
  return [
    { name: "h9_padtop", image: rings(128, false) },
    { name: "h9_padhalo", image: rings(128, true) },
    { name: "h9_padglow", image: glow() },
    { name: "h9_padrim", image: rim() },
    { name: "h9_padscreen", image: screen() },
  ];
}
