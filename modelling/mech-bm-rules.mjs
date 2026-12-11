// The Mech of no side (ARP_H9Mech's "Mech", sold by the Black Market): mech_ins_bot's mesh, bones and sequences in gunmetal, its camouflage gone.
// Only the textures change (smak reskin, by these rules), so it walks, aims and dies as the Insurrection's mech does.
//   node smak\bin\smak.mjs reskin H9XASH\ts\models\player\mech_ins_bot\mech_ins_bot.mdl modelling\mech-bm-rules.mjs
//        -o H9XASH\ts\models\player\mech_bm_bot\mech_bm_bot.mdl --pictures <folder>
// 1. Every pixel to dark steel: its light kept but squeezed towards one middle, so the camouflage's patches are a faint mottle and the shading stays.
// 2. Worn edges: where the picture was busy (its panel lines, rivets and edges), the steel rubbed bright.
// 3. A little rust, in patches by place, low on the legs more than on the hull.
import { workshop as W } from "../smak/src/index.mjs";

const lum = (c) => 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
const STEEL = [0.86, 0.9, 0.98];     // gunmetal's cold cast, times the light

export const rules = [
  (q) => {
    const L = lum(q.orig());
    const l = Math.min(0.62, Math.max(0.05, 0.27 + (L - 0.33) * 0.5));
    return [l * STEEL[0], l * STEEL[1], l * STEEL[2]];
  },
  (q) => {
    const edge = q.busy(2);
    if (edge < 0.18) return undefined;
    const t = Math.min(1, (edge - 0.18) * 2.2) * (0.55 + 0.45 * W.fbm3(q.p, 0.8, 7, 2));
    return W.mix(q.rgb, [0.6, 0.62, 0.66], t * 0.7);
  },
  { rust: 0.1, seed: 21 },
  { below: 0, rust: 0.08, seed: 37 },
];
