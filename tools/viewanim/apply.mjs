// A gun's clips put into its built v_ model: each sequence replaced where it stands (number, name, activity kept), its
// sound events set, and the clips' measures printed. Used by a gun's build/models.mjs, after buildGun. GPL-3.0-or-later.
import { readFileSync, writeFileSync } from "node:fs";
import { sequences, replaceSequence, events, setEvents } from "../../SMAK/src/index.mjs";
import { rigOf } from "./rig.mjs";
import { play, judge } from "./clip.mjs";

/**
 * `clips`: { sequence number: clip }; a clip's `sounds` [[frame, file under sound/]] become its 5004 events, the donor's go.
 * `names`: TS_ARMS or MAX_ARMS. `leftFrom`: { file, gun }, rigOf's, for a donor whose idle lets the left arm hang.
 */
export function applyClips(file, { gun, gunDef, clips, names, leftFrom = null, quiet = false }) {
  let mdl = readFileSync(file);
  const rig = rigOf(mdl, { gun, names, leftFrom: leftFrom && { mdl: readFileSync(leftFrom.file), gun: leftFrom.gun } });
  const def = gunDef(rig);
  const was = sequences(mdl);
  const lines = [];
  for (const [key, clip] of Object.entries(clips)) {
    const i = Number(key);
    if (was[i]?.name !== clip.name) throw new Error(`sequence ${i} is ${was[i]?.name}, not ${clip.name}`);
    const { frames, facts } = play(rig, def, clip);
    if (Math.abs(frames.length / clip.fps - was[i].frames / was[i].fps) > 0.01) lines.push(`note ${clip.name}: ${(frames.length / clip.fps).toFixed(2)} s, the donor's ${(was[i].frames / was[i].fps).toFixed(2)} s`);
    lines.push(...judge(clip, facts));
    mdl = replaceSequence(mdl, i, { frames, fps: clip.fps, loops: !!clip.loops });
    const kept = events(mdl, i).filter((e) => e.event !== 5004);
    const list = [...kept, ...(clip.sounds ?? []).map(([frame, options]) => ({ ...(kept[0] ?? { type: 0 }), frame, event: 5004, options }))];
    mdl = setEvents(mdl, i, list.sort((a, b) => a.frame - b.frame));
  }
  writeFileSync(file, mdl);
  if (!quiet) for (const l of lines) if (!l.startsWith("ok")) console.log(l);
  return { bytes: mdl.length, lines };
}
