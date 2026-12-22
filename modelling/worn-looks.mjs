// The seven ways a soldier of the game is worn: the looks, their layers, the broken glass and which plates are gone.
//
// Taken out of make-repuheavy-worn.mjs, which made them for the blue side, so that every side's worn soldiers go by ONE formula:
//   make-repuheavy-worn.mjs                                         the blue side (and the Insurgents' models it is run on)
//   ..\export-weapons\strategy\players\factions\build\worn.mjs     the yellow and the green side
// A model of another brightness hands makeLooks its own colours; what is painted where stays the same.
const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
const lum = (c) => 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];

/*
 * The donor is VERY dark: its armour sits at a median luminance under 0.10 and never
 * passes 0.30. Every colour below is picked against that rather than against what the
 * words suggest -- bare metal at 0.19 reads as a bright scratch on this model, while
 * steel asked for at its own natural brightness comes out looking like a white label,
 * which is exactly what it did on the proletarian's belt buckle.
 */
export const REPUHEAVY = {
  BARE:  [0.190, 0.183, 0.174],     // metal under the paint
  DUST:  [0.330, 0.300, 0.238],     // pale, dry, settles on upward faces
  SOOT:  [0.022, 0.020, 0.019],
  MUD:   [0.105, 0.082, 0.052],
  RUST:  [0.135, 0.070, 0.038],
  DRIED: [0.112, 0.030, 0.024],     // old blood
  FRESH: [0.232, 0.044, 0.036],
};

/*
 * The layers: what the picture says about itself, worked out ONCE before the first pass
 * and readable in every one.
 *
 * This replaces the mask code these scripts used to carry. The one that matters is
 * `plate`, because `dist.plate` is a SIGNED DISTANCE IN PIXELS to its edge -- positive
 * inside, negative outside -- and armour wears at its edges. Scratching by noise alone
 * wears the middle of a panel as readily as its corner, which is why it never looked
 * like use.
 */
export const layers = {
  // The emissive panels. Declared first so everything else can exclude them: they are
  // how a player is read at range and nothing here paints over them.
  blue: ({ rgb }) => rgb[2] > rgb[0] + 0.06 && rgb[2] > 0.12,

  // The armour shell: dark, not blue, and smooth rather than ridged or woven.
  plate: {
    fn: ({ rgb, busy, dist }) => dist.blue < -1 && lum(rgb) < 0.22 && busy(3) < 0.18,
    drop: 60,     // specks of shadow are not armour
    fill: 40,     // rivets and bolt holes are
    smooth: 2,    // so the rub line does not wander with the noise
  },
};

/** How exposed a point is: high, forward and outward-facing things get hit. */
const exposure = (p, n) => clamp(0.35 + 0.45 * n[2] + 0.35 * clamp((p[0] - 2.0) / 6));

/** The rub line just inside a plate's edge, where paint goes first. */
const rub = (dist) => (dist.plate > 0 && dist.plate < 2.6 ? clamp((2.6 - dist.plate) / 2.6) : 0);

// ── the variants ───────────────────────────────────────────────────────────
/*
 * Each is a pass function. They are handed the kit's `place` object and return a colour,
 * or nothing to leave the pixel as it is -- which is how the blue panels survive: every
 * one of these returns early on them.
 */
export function makeLooks(W, { BARE, DUST, SOOT, MUD, RUST, DRIED, FRESH } = REPUHEAVY) {
const n3 = (p, k, s, oct = 4) => W.fbm3(p, k, s, oct);
return {
  /* Sun and grit. Paint chalked off the high faces, pale dust packed into the creases. */
  dust: ({ p, n, rgb, dist, busy, edge }) => {
    if (dist.blue > -1) return undefined;
    let c = rgb;
    const up = clamp(n[2]);

    // Bleached where the sun lands, which is the top of everything.
    c = W.mix(c, W.times(c, 1.55), up * 0.45);

    // Grit settles in the creases, and a crease is where the picture is busy.
    c = W.mix(c, DUST, clamp((busy(3) - 0.10) / 0.22) * (0.30 + 0.35 * up) * 0.75);

    // Scoured back to metal along every plate edge, heavily.
    const scratch = rub(dist) * clamp((n3(p, 2.2, 401, 3) - 0.46) / 0.14);
    c = W.mix(c, BARE, scratch * 0.85 * exposure(p, n));
    if (edge < 2) c = W.mix(c, BARE, 0.35);

    return c;
  },

  /* Close to a blast: scorched up the front, metal bared where the heat stripped it. */
  soot: ({ p, n, rgb, dist, busy }) => {
    if (dist.blue > -1) {
      // The one thing done to the panels anywhere: the blast dulled them, it did not
      // put them out. A dead visor is a model you cannot read at range.
      return W.times(rgb, 0.70);
    }
    let c = rgb;
    const front = clamp((p[0] - 1.5) / 5.0);
    const up = clamp(n[2]);

    // Soot climbs: heaviest low on the front and thinning as it rises.
    const smoke = front * clamp(1.0 - (p[2] - 4) / 34) * clamp((n3(p, 0.8, 403, 4) - 0.44) / 0.16);
    c = W.mix(c, SOOT, smoke * 0.80);

    // Heat took the paint off the leading edges rather than scratching them.
    c = W.mix(c, BARE, rub(dist) * front * 0.75);
    c = W.mix(c, BARE, clamp((busy(3) - 0.16) / 0.20) * front * up * 0.40);

    return c;
  },

  /* Wet work. Filth from the waist down, rust creeping out of every chip. */
  mud: ({ p, n, rgb, dist, busy }) => {
    if (dist.blue > -1) return undefined;
    let c = rgb;
    const low = clamp(1.0 - (p[2] + 30) / 34);          // 1 at the boots, 0 at the head
    const down = clamp(-n[2]);

    // Caked where it is thrown up, and underneath where it clings.
    const cake = low * clamp((n3(p, 0.9, 407, 4) - 0.42) / 0.18);
    c = W.mix(c, MUD, cake * (0.55 + 0.35 * down) * 0.85);

    // Drips, which run down and so are long in z and narrow in y.
    const drip = low * clamp((W.fbm(p[1] * 2.4, p[2] * 0.20, 409, 4) - 0.56) / 0.09);
    c = W.mix(c, MUD, drip * 0.55);

    // Rust out of the chips, and the chips are at the plate edges.
    const chip = rub(dist) * clamp((n3(p, 2.6, 411, 3) - 0.50) / 0.12);
    c = W.mix(c, BARE, chip * 0.55);
    c = W.mix(c, RUST, chip * 0.60 + clamp((busy(3) - 0.14) / 0.24) * low * 0.30);

    return c;
  },

  /* Armour sound, the man less so. Other people's blood, thrown forward. */
  blooded: ({ p, n, rgb, dist }) => {
    if (dist.blue > -1) return undefined;
    let c = rgb;
    const front = clamp((p[0] - 1.8) / 4.5);
    const faces = clamp((n[0] - 0.15) / 0.5);

    // Spatter where it would actually land: forward-facing surfaces at chest height.
    const chest = front * faces * clamp(1 - Math.abs(p[2] - 14) / 16);
    c = W.mix(c, DRIED, chest * clamp((n3(p, 1.2, 413, 4) - 0.52) / 0.085) * 0.80);
    c = W.mix(c, FRESH, chest * clamp((n3(p, 3.2, 415, 2) - 0.625) / 0.040) * 0.70);

    // Worn into the forearms rather than spattered on them.
    const arms = clamp((Math.abs(p[1]) - 7.0) / 3.0) * clamp(1 - Math.abs(p[2] - 6) / 12);
    c = W.mix(c, DRIED, arms * clamp((n3(p, 1.0, 417, 3) - 0.47) / 0.13) * 0.65);

    // And heavy scratching, because he has been close enough to get it on him.
    c = W.mix(c, BARE, rub(dist) * clamp((n3(p, 2.4, 419, 3) - 0.44) / 0.15) * 0.80);

    return c;
  },

  /* Armour gone or taken. What is left is webbing over a bare under-suit. */
  stripped: ({ p, n, rgb, dist, busy }) => {
    if (dist.blue > -1) return undefined;
    let c = rgb;

    // The plate that remains is worn through to metal over most of its area, not just
    // at the edges: this is kit that has been kept going rather than maintained.
    const worn = clamp((n3(p, 1.3, 421, 4) - 0.44) / 0.18);
    c = W.mix(c, BARE, worn * 0.45 * exposure(p, n));
    c = W.mix(c, BARE, rub(dist) * 0.70);

    // Grime everywhere, deepest where nothing rubs it off.
    c = W.mix(c, W.times(MUD, 0.7), clamp((busy(3) - 0.12) / 0.26) * 0.35);
    c = W.mix(c, RUST, clamp((n3(p, 1.9, 423, 3) - 0.56) / 0.10) * 0.30);

    return W.times(c, 0.92);
  },
};
}

/**
 * One point of a lens or a visor: u, v its place on the glass (0 to 1, from the top left), c the colour there.
 * mode: "crack", "shatter", "smashed" (a hole with an eye in it), "clean".
 */
export function lensGlass(W, mode, u, v, c) {
  // Impact points: one off-centre for a crack, two for a shattered lens.
  const hits = mode === "shatter" ? [[0.34, 0.40], [0.68, 0.58]] : [[0.58, 0.44]];

  /*
   * "smashed": the LEFT lens gone entirely, with an eye in the socket.
   *
   * There is nothing behind this visor to see -- everything on the far side of it
   * is the helmet's own interior, and no texture on this model is skin. Cutting a
   * real hole with the masked flag would show the inside of his helmet and then
   * straight through him, which reads as a hole in the model rather than as a man.
   * So the eye is PAINTED into the socket. At the size a visor is on screen there
   * is no difference, and it depends on no engine flag.
   *
   * Only one side goes, so the two lenses read as different and the damage is
   * obviously damage rather than a texture fault.
   */
  if (mode === "smashed") {
    /*
     * BOTH LENSES WEAR THIS, because both lenses are the same pixels.
     *
     * The first version split the sheet down the middle and broke only the left half,
     * on the assumption that the two lenses sat on different parts of it. They do not.
     * Measured on every donor, each lens covers u 0.00..0.75 and v 0.13..0.94 -- the
     * same footprint, the same texels. So a cut at u 0.5 does not separate left from
     * right, it slices ACROSS BOTH: each lens got a piece of socket and a piece of
     * clean glass, at whatever size the cut happened to leave, and the result was one
     * huge amber eye and one that was still blue.
     *
     * Breaking one lens and not the other needs the two to stop sharing texels, which
     * is a UV change and not a paint. Until then this is drawn ONCE, centred on the
     * footprint the lenses actually occupy, so each eye comes out the same size and
     * in the middle of its own lens.
     */
    // The middle of what a lens actually covers, and how far it reaches, measured off
    // the models rather than assumed: u 0.00..0.75, v 0.13..0.94.
    const cx = 0.375, cy = 0.535;
    const RU = 0.375, RV = 0.405;

    const dx = (u - cx) / (RU * 0.88), dy = (v - cy) / (RV * 0.88);
    const r = Math.hypot(dx, dy) * (1 + 0.16 * Math.sin(Math.atan2(dy, dx) * 6));

    if (r < 1.0) {
      // Inside the socket: dark, with an eye in it.
      c = [0.030, 0.026, 0.024];

      // The eye fills a little over half the socket, which is what stops it reading
      // as a pinhole at one size and as a cartoon at another.
      const ex = (u - cx) / (RU * 0.52), ey = (v - cy) / (RV * 0.46);
      if (Math.hypot(ex, ey) < 1.0) {
        c = [0.62, 0.58, 0.54];                                        // sclera, not white
        const ir = Math.hypot((u - cx) / (RU * 0.24), (v - cy) / (RV * 0.26));
        if (ir < 1.0) c = [0.18, 0.15, 0.12];                          // iris
        if (ir < 0.45) c = [0.045, 0.040, 0.038];                      // pupil
        if (Math.hypot((u - cx + RU * 0.085) / (RU * 0.08),
                       (v - cy + RV * 0.090) / (RV * 0.08)) < 1.0) {
          c = [0.88, 0.88, 0.86];                                      // the catch-light
        }
        // The socket's rim shadows the top of it.
        c = W.times(c, 0.55 + 0.45 * clamp((ey + 1.0) / 1.2));
      }
      // Glass still in the rim, catching light.
      if (r > 0.86) c = W.mix(c, [0.55, 0.70, 0.85], (r - 0.86) / 0.14 * 0.5);
    } else if (r < 1.3) {
      // Crazed and bloodied just outside the break.
      c = W.mix(c, [0.020, 0.028, 0.045], clamp((1.3 - r) / 0.44) * 0.75);
      c = W.mix(c, [0.105, 0.028, 0.022], clamp((r - 1.0) / 0.30) * 0.45);
    }

    return c;
  }

  if (mode !== "clean") {
    let dark = 0, pale = 0;

    for (const [hx, hy] of hits) {
      const dx = u - hx, dy = v - hy;
      const r = Math.hypot(dx, dy);
      const a = Math.atan2(dy, dx);

      // Radial splits: a handful of lines out of the impact, wandering a little.
      const spokes = mode === "shatter" ? 9 : 5;
      const wobble = 0.22 * Math.sin(a * 7 + r * 22);
      const near = Math.abs(Math.sin(a * spokes / 2 + wobble));
      if (r > 0.04) dark = Math.max(dark, clamp((1 - near * 9)) * clamp(1 - r * 1.5));

      // The bruised ring right at the point of impact.
      pale = Math.max(pale, clamp(1 - r * 14));

      // Concentric rings, only on a shattered one.
      if (mode === "shatter") {
        const ring = Math.abs(Math.sin(r * 38)) < 0.16 ? clamp(1 - r * 2.2) : 0;
        dark = Math.max(dark, ring * 0.75);
      }
    }

    c = W.mix(c, [0.020, 0.028, 0.045], clamp(dark) * 0.85);       // the split itself
    c = W.mix(c, [0.62, 0.78, 0.92], clamp(pale) * 0.55);          // crazed glass, paler
  }
  return c;
}

/*
 * `look` is a LIST, so a variant can wear more than one.
 *
 * paint takes several passes and each sees what the one before left, so stacking soot
 * and blood is simply naming both: the scorching goes down, then the blood goes on top
 * of it, which is the right order -- he was burned and then bled on, and blood over
 * soot reads differently from soot over blood.
 */
export const VARIANTS = [
  { suffix: "_dust",       look: ["dust"],              strip: [],                lens: "clean" },
  { suffix: "_soot",       look: ["soot"],              strip: ["right"],         lens: "crack" },
  { suffix: "_mud",        look: ["mud"],               strip: [],                lens: "clean" },
  { suffix: "_blooded",    look: ["blooded"],           strip: [],                lens: "shatter" },
  { suffix: "_stripped",   look: ["stripped"],          strip: ["left", "right"], lens: "crack" },
  { suffix: "_soot_blood", short: "_sootbld", look: ["soot", "blooded"],   strip: ["right"],         lens: "shatter" },
  { suffix: "_smashed",    look: ["soot", "blooded"],   strip: ["right"],         lens: "smashed" },
];
