// The Cyclopus and the Insane Cancer, two bosses from the owner's model pack mwords.rar: models by Thomas von Winkler
// (msscript/models/monsters/winkler.txt). Each is a player model of The Specialists (TS's 171 sequences: briefcase_idle, walk2,
// run2, punchair, die_back ...), which the boss scripts play by name. One change makes it a monster's model, nothing else is
// touched: it stands on its feet. A player model's origin is the middle of the player's box, a monster's is at its feet; the root
// bone (its default position, which every frame adds to) and each sequence's box are raised by LIFT.
//
//   node models/monsters/mwords.mjs <pack folder>
//
// <pack folder> is where mwords.rar was unpacked (<name>/<name>.mdl). It is only read. Writes built/msscript/monsters/<out>.mdl
// beside the other monsters (tools/package.mjs installs them) and prints each file's MD5.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from "node:fs";
import { createHash } from "node:crypto";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "built/msscript/monsters");
const PACK = process.argv[2];
if (!PACK || !existsSync(PACK)) { console.log("usage: node models/monsters/mwords.mjs <pack folder>"); process.exit(2); }

// [file in the pack, file written, how far it is raised]
const MODELS = [
  ["insanecancer", "insanecancer", 36],
  ["cyclopus_v1", "cyclopus", 40], // its feet are 40 under the origin in briefcase_idle and walk2
];

const SEQ_SIZE = 176;

function build([src, out, lift]) {
  const d = readFileSync(join(PACK, src, src + ".mdl"));
  if (d.toString("latin1", 0, 4) !== "IDST" || d.readInt32LE(4) !== 10) throw new Error(`${src}: not a studio model of version 10`);
  if (d.readInt32LE(72) !== d.length) throw new Error(`${src}: its length says ${d.readInt32LE(72)}, the file has ${d.length}`);
  const h = (o) => d.readInt32LE(o);
  const numbones = h(140), boneindex = h(144), numseq = h(164), seqindex = h(168);
  if (!h(180)) throw new Error(`${src}: no textures inside (a T.mdl would be needed)`);
  for (let b = 0; b < numbones; b++) {
    const o = boneindex + b * 112;
    if (h(o + 32) === -1) d.writeFloatLE(d.readFloatLE(o + 64 + 8) + lift, o + 64 + 8);
  }
  for (let s = 0; s < numseq; s++) {
    const o = seqindex + s * SEQ_SIZE;
    d.writeFloatLE(d.readFloatLE(o + 104) + lift, o + 104);
    d.writeFloatLE(d.readFloatLE(o + 116) + lift, o + 116);
  }
  writeFileSync(join(OUT, out + ".mdl"), d);
  console.log(`${out}.mdl: ${d.length} bytes, raised ${lift}, md5 ${createHash("md5").update(d).digest("hex")}`);
}

mkdirSync(OUT, { recursive: true });
for (const m of MODELS) build(m);
