// Builds the monsters of the Mars outpost and its hive into msscript/models/monsters/built/ (laid out as the game's models/
// folder: built/msscript/monsters/<name>.mdl) and draws their previews (idle, walk or run, attack, death) into the
// folder given by --previews (default <PREVIEWS>/monsters, msscript/paths.mjs).
//   node build.mjs [--previews <folder>] [--only robot_grunt,mutant,...]
// Needs SMAK (SMAK_DIR, default the repository's SMAK submodule, read only) and Classic's monster models (MSC_MODELS:
// MSRevive/assets, GPLv3), which are read and never copied: every picture in the built files is painted again here.
// The robot grunt is made from our own E1g robot instead (robot_grunt_src/, see robot_grunt.mjs).
import { writeFileSync, mkdirSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { smak, writePng, MSR_MODELS, fillUnworn } from "./lib/base.mjs";
import { paths } from "../../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "built/msscript/monsters");
const args = process.argv.slice(2);
const opt = (name, def) => (args.includes(name) ? args[args.indexOf(name) + 1] : def);
const PREV = opt("--previews", join(paths.PREVIEWS, "monsters"));
const only = opt("--only", "").split(",").filter(Boolean);
mkdirSync(OUT, { recursive: true });

// name -> the module, the body to draw, the sequences to preview: [label, sequence name, frame]
const jobs = {
  // RG: the robot of the figures research (E1g) on TS's skeleton; its walk is TS's run, so walk and run are one
  robot_grunt: { body: 0, shots: [["idle", "idle1", 8], ["walk", "walk", 4], ["run", "walk", 15], ["attack", "attack1", 2], ["flinch", "llflinch", 4], ["death", "dieheadshot", 45]] },
  mutant: { body: 0, shots: [["idle", "idle1", 8], ["walk", "walk", 20], ["attack", "attack1", 14], ["death", "dieheadshot", 18]] },
  crawler_drone: { body: 0, shots: [["idle", "idle1", 8], ["run", "run", 15], ["attack", "attack", 14], ["death", "die", 20]] },
  flying_drone: { body: 0, shots: [["idle", "IdleFlyNormal", 5], ["fly", "IdleFlyNormal", 18], ["attack", "Bite", 16], ["death", "Die", 25]] },
  spider_mech: { body: 0, shots: [["idle", "idle", 5], ["walk", "run", 15], ["attack", "attack", 12], ["death", "die", 25]] },
  // the hive's monsters (lib/hive.mjs), each with the toxic, acid and alpha kinds as skins 1 to 3 (lib/skins.mjs)
  ant_mutant: { body: 0, shots: [["idle", "idle", 5], ["walk", "walk", 10], ["attack", "attack", 10], ["death", "die", 14]] },
  soldier_ant_mutant: { body: 0, shots: [["idle", "idle", 5], ["walk", "walk", 10], ["attack", "attack", 10], ["death", "die", 14]] },
  beak_mutant: { body: 0, shots: [["idle", "idle", 10], ["run", "run", 15], ["attack", "bite", 20], ["death", "diesimple", 36]] },
  chumtoad_mutant: { body: 0, shots: [["idle", "idle", 10], ["hop", "hop_1", 9], ["attack", "flinch2", 6], ["death", "die3", 40]] },
  demonwing_mutant: { body: 0, shots: [["hover", "Hover", 4], ["fly", "Flying_cycler", 13], ["attack", "Attack_claw", 7], ["death", "Die_on_ground", 40]] },
  big_demonwing_mutant: { body: 0, shots: [["hover", "Hover", 4], ["fly", "Flying_cycler", 13], ["attack", "Attack_claw", 7], ["death", "Die_on_ground", 40]] },
  huge_demonwing_mutant: { body: 0, shots: [["hover", "Hover", 4], ["fly", "Flying_cycler", 13], ["attack", "Attack_claw", 7], ["death", "Die_on_ground", 40]] },
  fire_demonwing_mutant: { body: 0, shots: [["hover", "Hover", 4], ["fly", "Flying_cycler", 13], ["attack", "Attack_claw", 7], ["death", "Die_on_ground", 40]] },
  hunter_mutant: { body: 0, shots: [["idle", "idle_1", 30], ["run", "run", 12], ["attack", "bite", 14], ["death", "die", 30]] },
  horror_mutant: { body: 0, shots: [["idle", "idle1", 8], ["fly", "fly1", 12], ["attack", "bite1", 12], ["death", "die", 36]] },
  ravenous_mutant: { body: 0, shots: [["idle", "idle1", 8], ["run", "anim_run", 15], ["attack", "attack1", 14], ["death", "anim_death_stand", 31]] },
  ember_ravenous_mutant: { body: 0, shots: [["idle", "idle1", 8], ["run", "anim_run", 15], ["attack", "attack1", 14], ["death", "anim_death_stand", 31]] },
  pale_ravenous_mutant: { body: 0, shots: [["idle", "idle1", 8], ["run", "anim_run", 15], ["attack", "attack1", 14], ["death", "anim_death_stand", 31]] },
  skeleton_mutant: { body: 0, shots: [["idle", "idle1", 8], ["walk", "walk", 20], ["attack", "attack1", 14], ["death", "diesimple", 20]] },
  great_shambler_mutant: { body: 0, shots: [["idle", "idle1", 8], ["walk", "walk", 20], ["attack", "attack1", 14], ["death", "diebackward", 30]] },
  tube_mutant: { body: 0, shots: [["idle", "idle", 10], ["walk", "walk", 9], ["attack", "shoot", 10], ["death", "diesimple", 17]] },
  huge_mutant: { body: 0, shots: [["idle", "idle1", 8], ["walk", "walk", 20], ["attack", "attack1", 14], ["death", "dieheadshot", 26]] },
  lobber_mutant: { body: 1, shots: [["idle", "idle0", 10], ["run", "run", 12], ["throw", "throw_rock", 30], ["death", "die_fall", 40]] },
  // the Crystal Lobber: the Lobber's alpha paint, a cluster of the asteroid's crystals in its hand and growing from it; skins 0 to 5 the kinds
  lobber_mutant_crystal: { body: 1, skin: 1, shots: [["idle", "idle0", 10], ["run", "run", 12], ["throw", "throw_rock", 20], ["death", "die_fall", 40]] },
  boss_tubequeen: { body: 0, shots: [["idle", "idle1", 10], ["attack", "clawattack", 20], ["spell", "spell_loop", 10], ["death", "death", 135]] },
};
for (const [name, job] of Object.entries(jobs)) {
  if (only.length && !only.includes(name)) continue;
  const { build } = await import(pathToFileURL(join(HERE, name + ".mjs")).href);
  const { mdl, src, blank } = build();
  // no picture of the old model stays in the file: the unused ones were replaced; their old bytes are zeroed
  const { scrub } = await import(pathToFileURL(join(HERE, "../lib/scrub.mjs")).href);
  // MN: no old picture around the islands (see fillUnworn), before the old bytes are scrubbed
  const fill = fillUnworn(mdl, { pose: { seq: 0, frame: 0, body: job.body }, skip: blank });
  console.log(`${name}: unworn pixels filled ${JSON.stringify(fill.filled)}`);
  const clean = blank.length ? scrub(fill.mdl, src, { blank }).mdl : fill.mdl;
  const c = smak.check(clean, "goldsrc", { source: src });
  if (c.errors.length) throw new Error(`${name}: ${c.errors.join("; ")}`);
  for (const w of c.warnings) if (!/inherited/.test(w)) console.log(`  WARN ${name}: ${w}`);
  writeFileSync(join(OUT, name + ".mdl"), clean);
  console.log(`${name}: ${clean.length} bytes, ${c.facts.find((f) => /bytes/.test(f))}`);
  const seqs = smak.sequences(clean);
  const tiles = [];
  for (const [label, seqName, frame] of job.shots) {
    const seq = seqs.findIndex((s) => s.name === seqName);
    if (seq < 0) throw new Error(`${name}: no sequence ${seqName}`);
    const f = Math.min(frame, seqs[seq].frames - 1);
    tiles.push(smak.render(clean, { view: "orbit", body: job.body, skin: job.skin ?? 0, seq, frame: f, yaw: 35, pitch: 8, width: 380, height: 380, zoom: 1.15 }));
  }
  writePng(join(PREV, name + ".png"), smak.tile(tiles, 4, job.shots.map(([l, s, f]) => `${l} (${s} ${f})`)));
}
