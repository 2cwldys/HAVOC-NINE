// The sky over Rustwater: ash and smoke lit from beneath by a low, bloody sun in the west-south-west, the far ridges a shade under the haze.
//   node sky.mjs      the six sides into out/gfx/env (h9rust*.tga), where the renders read them; production copies them to ts/gfx/env
// SMAK's makeSky paints it; every pixel is a function of its direction alone, so the sides meet with no seam.
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { M, OUT, SKY } from "./lib.mjs";
/** The sun's light (light_environment): it travels to `yaw` (degrees, anticlockwise from east), coming down at `pitch`. */
export const SUN = { yaw: 20, pitch: -30, color: [255, 206, 168], brightness: 190, diffuse: [140, 120, 108, 100] };
export const SKY_DESC = {
  zenith: [0.2, 0.17, 0.16], horizon: [0.62, 0.42, 0.3], ground: [0.24, 0.18, 0.14], haze: 0.85,
  clouds: { cover: 0.7, colour: [0.34, 0.27, 0.24], scale: 2.4, seed: 17 },
  sun: { yaw: SUN.yaw, pitch: SUN.pitch, size: 5, glow: 30, colour: [1, 0.66, 0.42] },
  hills: { height: 2.6, colour: [0.3, 0.22, 0.18], seed: 9, roughness: 0.8 },
  stars: 0,
};
/** The six sides into out/gfx/env. */
export function paintSky() {
  const sky = M.makeSky({ ...SKY_DESC, size: 256 }), env = join(OUT, "gfx", "env");
  mkdirSync(env, { recursive: true });
  sky.sides.forEach((side, k) => writeFileSync(join(env, `${SKY}${M.SKY_SIDES[k]}.tga`), M.writeTga(side)));
  return { env, mean: sky.mean };
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const { env, mean } = paintSky();
  console.log(`six sides of ${SKY} into ${env}; mean ${mean.map((v) => Math.round(v)).join(" ")}`);
}
