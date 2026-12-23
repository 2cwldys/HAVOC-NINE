// st_helipad.mdl (HAVOC 9 Strategy): the Helipad. A square landing deck 480 x 480 (x and y -240..240), its top at z 4: steel plate
// on concrete, a painted touchdown circle and a big H (pale), a band and corner marks in the side's colour, hazard edges, fullbright
// edge lamps, tie-down rings. Props only in the corners, outside a radius of 250 from the centre (the rotor turns there): a windsock
// on a pole (110 tall) at +x +y, a lit fuel bowser with a pump console at -x +y, crates at +x -y, a fire point at -x -y.
// Origin: the floor at the centre. Collision (st_build): 240 x 240 x 4. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, fbm, step } from "./lib.mjs";
import { emblem, stencil, painted, teamPaint, mir, PALE, DARKSTEEL, GREYGREEN, STEEL } from "./lib.mjs";

const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const H = 240, T = 4;

export function helipad() {
  const deck = [block(-H, H, -H, H, 0, T, { bevel: 0.8 })];
  // edge lamps every 60 along each edge, inset 5
  const lampB = [];
  for (let t = -210; t <= 210; t += 60) for (const [x, y] of [[t, H - 6], [t, -H + 6], [H - 6, t], [-H + 6, t]]) lampB.push(block(x - 2.5, x + 2.5, y - 2.5, y + 2.5, T, T + 3, { bevel: 0.8 }));
  // tie-down rings: a flat U of bar on the deck, 8 round the circle
  const rings = [];
  for (let i = 0; i < 8; i++) {
    const t = (i * Math.PI) / 4 + Math.PI / 8, x = 195 * Math.cos(t), y = 195 * Math.sin(t), c = Math.cos(t), s = Math.sin(t);
    const P = (u, v, z) => [x + c * u - s * v, y + s * u + c * v, z];
    rings.push(bar(P(-4, -5, T + 1), P(-4, 5, T + 1), 1.4, 1.4), bar(P(-4, 5, T + 1), P(4, 5, T + 1), 1.4, 1.4), bar(P(4, 5, T + 1), P(4, -5, T + 1), 1.4, 1.4), block(x - 6, x + 6, y - 6, y + 6, T, T + 0.4));
  }
  // the windsock (+x +y): base plate, pole, swivel arm, five cone segments, a lamp on the top
  const WX = 205, WY = 205;
  const pole = [block(WX - 8, WX + 8, WY - 8, WY + 8, T, T + 3, { bevel: 1 }), S.cyl(at(WX, WY, T + 3), 2.6, 0, 94, { n: 8, r1: 1.7 }), S.cyl(at(WX, WY, 97), 3.2, 0, 4, { n: 8 }), bar([WX, WY, 102], [WX - 5, WY - 5, 102], 1.2, 1.2)];
  const ax = [-0.68, -0.68, -0.1], sock = [];
  const lamp = [S.ball([WX, WY, 105.5], 2.4, [0, 0, 1], { n: 8 })];
  const seg = (k) => {
    const r0 = 9 - k * 1.3, r1 = 9 - (k + 1) * 1.3, len = 11.5, o = [WX - 5 + ax[0] * k * len, WY - 5 + ax[1] * k * len, 102 + ax[2] * k * len];
    return S.lathe(S.place(o, ax), [[r0, 0], [r1, len]], { n: 10 });
  };
  const sockA = [0, 2, 4].map(seg), sockB = [1, 3].map(seg);
  void sock;
  // the fuel bowser (-x +y): a chassis, a horizontal tank with end caps and bands, a pump console with a lit read-out, a hose reel, a hose
  const BX = -215, BY = 205;
  const chassis = [block(BX - 22, BX + 22, BY - 15, BY + 15, T, T + 6, { bevel: 1 }), block(BX + 20, BX + 44, BY - 12, BY + 12, T, T + 38, { bevel: 1 })]; // pump block at x -195..-171
  const tank = [S.tube([BX - 22, BY, 24], [BX + 18, BY, 24], 13, { n: 12, bevel: 1.5 })];
  const bands = [-14, 6].map((x) => S.tube([BX + x, BY, 24], [BX + x + 3, BY, 24], 13.6, { n: 12 }));
  const hoseReel = [S.tube([BX + 14, BY - 17, 34], [BX + 14, BY - 12, 34], 6, { n: 10 }), bar([BX + 18, BY - 18, 28], [BX + 18, BY - 18, 40], 1, 1)];
  const hose = [bar([BX + 44, BY - 4, T + 14], [BX + 48, BY - 10, T + 6], 1.8, 1.8), bar([BX + 48, BY - 10, T + 6], [BX + 40, BY - 24, T + 1], 1.8, 1.8)];
  const readout = [block(BX + 44, BX + 44.8, BY - 7, BY + 7, T + 22, T + 32)];
  const lampB2 = [S.ball([BX - 2, BY, 40.5], 2.2, [0, 0, 1], { n: 8 })];
  // crates (+x -y): three stacked; a fire point (-x -y): a post with a red box, a reel, an extinguisher pair, a sign
  const CX = 205, CY = -205;
  const crates = [block(CX - 18, CX + 4, CY - 12, CY + 12, T, T + 18, { bevel: 1 }), block(CX + 6, CX + 26, CY - 14, CY + 8, T, T + 16, { bevel: 1 }), block(CX - 14, CX + 2, CY - 9, CY + 9, T + 18, T + 34, { bevel: 1 }), block(CX + 6, CX + 20, CY + 10, CY + 24, T, T + 12, { bevel: 1 })];
  const crateBands = [block(CX - 18.4, CX + 4.4, CY - 1, CY + 1, T, T + 18.4), block(CX - 14.4, CX + 2.4, CY - 1, CY + 1, T + 18, T + 34.4)];
  const FX = -205, FY = -205;
  const fire = [block(FX - 10, FX + 10, FY - 5, FY + 5, T, T + 36, { bevel: 1 }), bar([FX - 9, FY - 6, T], [FX - 9, FY - 6, T + 50], 1.6, 1.6), bar([FX + 9, FY - 6, T], [FX + 9, FY - 6, T + 50], 1.6, 1.6), block(FX - 14, FX + 14, FY - 7, FY - 5, T + 40, T + 56, { bevel: 0.6 })];
  const fireRed = [block(FX - 8, FX + 8, FY + 5, FY + 6, T + 6, T + 30), ...[-5, 5].map((dx) => S.tube([FX + dx, FY + 9, T], [FX + dx, FY + 9, T + 24], 3, { n: 10, bevel: 1 }))];
  const pad = [block(FX - 20, FX + 20, FY - 14, FY + 22, T, T + 1.2, { bevel: 0.4 }), block(BX - 22, BX + 50, BY - 28, BY + 20, T, T + 1.2, { bevel: 0.4 })];

  return {
    name: "st_helipad",
    layout: "packed",
    parts: [
      { tex: "st_helipad_deck", tris: trisOf(deck) },
      { tex: "st_helipad_steel", tris: trisOf([...rings, ...pole, ...chassis, ...hoseReel, ...fire, ...pad]) },
      { tex: "st_helipad_lamp", tris: trisOf([...lampB, ...lamp, ...lampB2]) },
      { tex: "st_helipad_sockA", tris: trisOf(sockA) },
      { tex: "st_helipad_sockB", tris: trisOf(sockB) },
      { tex: "st_helipad_tank", tris: trisOf([...tank, ...hose]) },
      { tex: "st_helipad_team", tris: trisOf([...bands, ...readout.slice(0, 0)]) },
      { tex: "st_helipad_read", tris: trisOf(readout) },
      { tex: "st_helipad_crate", tris: trisOf([...crates, ...crateBands]) },
      { tex: "st_helipad_red", tris: trisOf(fireRed) },
    ],
    textures: {
      st_helipad_deck: tex("st_helipad_deck", (axis, a, b, f, sign) => {
        const s = 301, stage = stageOf(f);
        if (axis !== "z" || sign < 0) return wear(mix(concrete(a, b, s, 0.8), [0.3, 0.25, 0.2], 0.4), a, b, s, stage);
        const edge = H - Math.max(Math.abs(a), Math.abs(b)); // distance in from the edge
        let c = mix(painted(a, b, s, [0.3, 0.32, 0.3], 0.2), concrete(a, b, s + 1, 0.8), 0.35 * step(0.5, 0.7, fbm(a * 0.02, b * 0.02, s + 2, 2)));
        // steel plates 60 square: dark seams, rivets
        const pa = (((a + 30) % 60) + 60) % 60, pb = (((b + 30) % 60) + 60) % 60;
        if (pa < 1.2 || pb < 1.2) c = times(c, 0.55);
        else if ((pa < 5 || pa > 55) && (pb < 5 || pb > 55) && ((pa - 3) % 52) ** 2 + ((pb - 3) % 52) ** 2 < 3) c = times(c, 1.3);
        c = mix(c, [0.2, 0.17, 0.13], 0.35 * step(0.55, 0.8, fbm(a * 0.03, b * 0.03, s + 5, 3))); // tyre and oil
        // the markings
        const d = Math.hypot(a, b);
        const hBar = (Math.abs(b) < 36 && Math.abs(b) > 22 && Math.abs(a) < 62) || (Math.abs(a) < 7 && Math.abs(b) < 36); // the H, its legs along x (the legs at y +-29, the bar across)
        if (hBar || (d > 140 && d < 150)) c = times(PALE, 0.86 + 0.14 * fbm(a * 0.3, b * 0.3, s + 9, 2));
        if (d > 156 && d < 160 && ((Math.floor(Math.atan2(b, a) * 14) % 2) + 2) % 2 === 0) c = times(PALE, 0.8); // a dashed outer ring
        if (edge > 16 && edge < 26) c = teamPaint(a, b, s, f);
        if (edge < 8) c = hazard(a, b, s, 12, 0.35);
        if (edge >= 8 && edge < 11) c = DARKSTEEL;
        const corner = Math.abs(a) > H - 62 && Math.abs(b) > H - 62 && Math.abs(a) < H - 30 && Math.abs(b) < H - 30; // team squares in the corners
        if (corner && edge > 30) c = teamPaint(a, b, s + 3, f);
        if (Math.abs(b) < 3 && Math.abs(a - 190) < 24 && edge > 28) c = PALE; // pad marker
        if (axis === "z" && emblem(a, b, teamOf(f), 0, -200, 16, 1)) c = teamPaint(a, b, s, f);
        if (stencil(a, b, "H9 LZ", 0, 100, 14, 1)) c = times(PALE, 0.85);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 256, weights: [1, 1, 1, 1, 1, 0.25] }),
      st_helipad_steel: tex("st_helipad_steel", (axis, a, b, f) => {
        const s = 303;
        let c = painted(a, b, s, [0.34, 0.36, 0.32], 0.4);
        if (axis === "z" && b > 0 && a < 0 && Math.abs(a + 195) < 60) c = mix(c, DARKSTEEL, 0.4);
        return wear(c, a, b, s, stageOf(f));
      }, 0, undefined, { size: 128 }),
      st_helipad_lamp: glow("st_helipad_lamp", () => [1, 0.72, 0.25], 16),
      st_helipad_read: glow("st_helipad_read", (axis, a, b) => ((((a + b) / 2) % 1) + 1) % 1 < 0.5 ? [0.3, 1, 0.45] : [0.15, 0.6, 0.25], 16),
      st_helipad_sockA: tex("st_helipad_sockA", (axis, a, b, f) => wear(mix([0.9, 0.38, 0.08], [0.7, 0.3, 0.1], fbm(a * 0.4, b * 0.4, 305, 2)), a, b, 305, Math.min(2, stageOf(f))), 0, undefined, { size: 32 }),
      st_helipad_sockB: tex("st_helipad_sockB", (axis, a, b, f) => wear(mix([0.85, 0.84, 0.8], [0.6, 0.58, 0.52], fbm(a * 0.4, b * 0.4, 307, 2)), a, b, 307, Math.min(2, stageOf(f))), 0, undefined, { size: 32 }),
      st_helipad_tank: tex("st_helipad_tank", (axis, a, b, f) => {
        const s = 309;
        let c = painted(a, b, s, [0.48, 0.44, 0.22], 0.35);
        if (Math.abs(b - 24) < 2.4 && axis !== "x") c = [0.75, 0.55, 0.1];
        return wear(c, a, b, s, stageOf(f));
      }, 0, undefined, { size: 128 }),
      st_helipad_team: tex("st_helipad_team", (axis, a, b, f) => wear(teamPaint(a, b, 311, f), a, b, 311, stageOf(f)), 0, undefined, { size: 32 }),
      st_helipad_crate: tex("st_helipad_crate", (axis, a, b, f) => {
        const s = 313;
        let c = painted(a, b, s, [0.3, 0.32, 0.2], 0.4);
        if (((a * 3 + b * 5) % 8 + 8) % 8 < 0.9) c = times(c, 0.6);
        return wear(c, a, b, s, stageOf(f));
      }, 0, undefined, { size: 128 }),
      st_helipad_red: tex("st_helipad_red", (axis, a, b, f) => wear(painted(a, b, 315, [0.6, 0.1, 0.07], 0.3), a, b, 315, stageOf(f)), 0, undefined, { size: 64 }),
    },
  };
}
