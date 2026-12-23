// Pictures of a made model aimed at a place on it, drawn by SMAK.
//
//   node smak_look.mjs job.json
//
// job.json: { smak: "<SMAK>/src/index.mjs", shots: [{ mdl, out: "NAME.png", seq (number or name), frame, yaw, pitch, target: [x, y, z] in
//             that pose or null, units: how many units of the model the picture's shorter side shows, width, height }] }
// Prints one line of JSON: { ok, shots }.
// ASCII only.
import { readFileSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";

const job = JSON.parse(readFileSync(process.argv[2], "utf8"));
const S = await import(pathToFileURL(job.smak).href);
for (const s of job.shots) {
  const { width = 480, height = 640, seq = null, frame = 0, yaw = 20, pitch = 5 } = s;
  // "within" says how far the picture reaches from its middle: with it, two models are drawn to one scale from one place
  const within = s.target && s.units ? { mid: s.target, far: s.units * 0.5 } : undefined;
  const pic = S.render(readFileSync(s.mdl), { seq, frame, yaw, pitch, width, height, within, target: s.target ?? undefined });
  writeFileSync(s.out, S.png(pic.width ?? width, pic.height ?? height, pic.rgba));
}
console.log(JSON.stringify({ ok: true, shots: job.shots.length }));
