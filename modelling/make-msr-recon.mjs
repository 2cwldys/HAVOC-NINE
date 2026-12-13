// MSR_Recon with RepuHeavy's animations: every one of its 171 animations replaced, frame for frame, by RepuHeavy's.
//
//     node make-msr-recon.mjs <MSR_Recon.mdl> [<RepuHeavy.mdl>] [<out.mdl>]
//
// The defaults: RepuHeavy from H9XASH, and the result written to H9XASH\ts\models\player\MSR_Recon\MSR_Recon.mdl.
//
// WHY A STRAIGHT COPY WORKS. Both are built on The Specialists' skeleton: the same 22 bones at the same rest
// positions (to the hundredth), the same 171 animations in the same order, the same events, hit boxes, attachments
// and bone controllers. Only the bone ORDER differs (Testa is bone 21 in MSR_Recon and 13 in RepuHeavy), so every
// frame is copied bone by bone by name, never by number. The mesh, its textures, hit boxes and attachments stay
// MSR_Recon's: the bones it hangs on move as RepuHeavy's do.
//
// What changes, besides the motion itself: the frame counts of seven animations (idle_onehanded, aim_onehanded,
// aim_akimbo, wheel_l, walljump_end, walljump_climb, ...), and combat_idle_low and crouch_idle become aimed (two
// blends, up and down from -60 to 60), as RepuHeavy's are. replaceSequence does not set how a blend is aimed, so
// this writes those six values of each animation itself, then reads everything back and fails on any difference.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = resolve(HERE, "..");
const K = await import(pathToFileURL(join(ROOT, "SMAK", "src", "index.mjs")).href);

const [msrPath, rhArg, outArg] = process.argv.slice(2);
if (!msrPath) {
  console.error("usage: node make-msr-recon.mjs <MSR_Recon.mdl> [<RepuHeavy.mdl>] [<out.mdl>]");
  process.exit(2);
}
const rhPath = rhArg ?? join(ROOT, "H9XASH/ts/models/player/RepuHeavy/RepuHeavy.mdl");
const outPath = outArg ?? join(ROOT, "H9XASH/ts/models/player/MSR_Recon/MSR_Recon.mdl");

const msr = readFileSync(msrPath);
const rh = readFileSync(rhPath);

// ---- the two skeletons must be the same one, in whatever order ---------------------------------------------
const mb = K.bones(msr), rb = K.bones(rh);
const fail = (why) => {
  console.error("FAIL: " + why);
  process.exit(1);
};
if (mb.length !== rb.length) fail(`${mb.length} bones against RepuHeavy's ${rb.length}`);
const rIndex = new Map(rb.map((b, i) => [b.name, i]));
const toRh = mb.map((b) => {
  const j = rIndex.get(b.name);
  if (j === undefined) fail(`RepuHeavy has no bone "${b.name}"`);
  const p = rb[j];
  const parentName = (bones, i) => (i < 0 ? null : bones[i].name);
  if (parentName(mb, b.parent) !== parentName(rb, p.parent)) fail(`"${b.name}" hangs from another bone in RepuHeavy`);
  const far = Math.max(...b.pos.map((v, k) => Math.abs(v - p.pos[k])));
  if (far > 0.05) fail(`"${b.name}" rests ${far.toFixed(3)} units from where RepuHeavy's does`);
  return j;
});

const ms = K.sequences(msr), rs = K.sequences(rh);
if (ms.length !== rs.length) fail(`${ms.length} animations against RepuHeavy's ${rs.length}`);
ms.forEach((s, i) => {
  if (s.name !== rs[i].name) fail(`animation ${i} is ${s.name} here and ${rs[i].name} in RepuHeavy`);
  if (s.group || rs[i].group) fail(`${s.name} is kept in another file`);
});

const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

// ---- every animation, every blend, every frame --------------------------------------------------------------
let out = msr;
rs.forEach((s, i) => {
  const blends = Array.from({ length: s.blends }, (_, blend) =>
    K.readSequence(rh, i, blend).frames.map((frame) => toRh.map((j) => frame[j])),
  );
  out = K.replaceSequence(out, i, {
    blends,
    fps: s.fps,
    loops: s.loops,
    activity: s.activity,
    actweight: s.actweight,
    movement: s.movement,
    motiontype: s.motiontype,
  });
  // the events are already RepuHeavy's on every animation (checked below); setEvents would only write them
  // again at the end of the file
  if (!same(K.events(msr, i), K.events(rh, i))) out = K.setEvents(out, i, K.events(rh, i));
});

// ---- how each blend is aimed: mstudioseqdesc_t's blendtype[2], blendstart[2], blendend[2] (studio.h) --------
// studiohdr_t keeps numseq at 164 and seqindex at 168; a sequence is 176 bytes, the blend values at 128, 136, 144.
const numseq = out.readInt32LE(164), seqindex = out.readInt32LE(168);
if (numseq !== rs.length) fail(`the header says ${numseq} animations`);
rs.forEach((s, i) => {
  const at = seqindex + i * 176;
  for (let axis = 0; axis < 2; axis++) {
    out.writeInt32LE(s.blendtype[axis], at + 128 + axis * 4);
    out.writeFloatLE(s.blendstart[axis], at + 136 + axis * 4);
    out.writeFloatLE(s.blendend[axis], at + 144 + axis * 4);
  }
});

// ---- the bytes no longer used, taken out ----------------------------------------------------------------------
// SMAK never moves what it replaces: each replaceSequence wrote the new animation at the end of the file and moved
// the textures after it, leaving the old animations and 170 old copies of the pictures behind (8.9 MB for a 3.3 MB
// model). Two ranges are dead, as every offset of the file says: the old animations (from the first of them to the
// table of animations) and everything between the skin table and the first new animation. Both are cut, and every
// offset after a cut moves back by what was cut before it. What is read back below goes through all of them.
function offsetsOf(b) {
  const i32 = (o) => b.readInt32LE(o);
  const fields = [144, 152, 160, 168, 176, 184, 188, 200, 208, 216, 224, 232, 240];
  for (let s = 0, seqi = i32(168); s < i32(164); s++) for (const o of [52, 64, 88, 92, 124]) fields.push(seqi + s * 176 + o);
  for (let t = 0, texi = i32(184); t < i32(180); t++) fields.push(texi + t * 80 + 76);
  for (let p = 0, bpi = i32(208); p < i32(204); p++) {
    const bp = bpi + p * 76;
    fields.push(bp + 72);
    for (let m = 0, mi = i32(bp + 72); m < i32(bp + 64); m++) {
      const mo = mi + m * 112;
      for (const o of [76, 84, 88, 96, 100, 108]) fields.push(mo + o);
      for (let k = 0, meshi = i32(mo + 76); k < i32(mo + 72); k++) fields.push(meshi + k * 20 + 4, meshi + k * 20 + 16);
    }
  }
  return fields;
}
function compact(b, oldAnimsFrom) {
  const i32 = (o) => b.readInt32LE(o);
  const fields = offsetsOf(b), places = fields.map(i32);
  const anims = Array.from({ length: i32(164) }, (_, s) => i32(i32(168) + s * 176 + 124));
  const skinEnd = i32(200) + i32(192) * i32(196) * 2;
  const gaps = [
    [oldAnimsFrom, i32(168)],                                             // the old animations
    [skinEnd, Math.min(...places.filter((p) => p >= skinEnd && p > 0))],  // the old copies of the pictures
  ].filter(([a, z]) => z > a);
  for (const [a, z] of gaps) {
    const inside = places.filter((p) => p > a && p < z);
    if (inside.length) fail(`an offset points into bytes thought dead (${a} to ${z}): ${inside.slice(0, 3)}`);
    if (anims.some((p) => p >= a && p < z)) fail("an animation is in bytes thought dead");
  }
  const cutBefore = (p) => gaps.reduce((n, [a, z]) => n + (p >= z ? z - a : 0), 0);
  const kept = [];
  let from = 0;
  for (const [a, z] of gaps) kept.push(b.subarray(from, a)), (from = z);
  kept.push(b.subarray(from));
  const c = Buffer.concat(kept);
  // the fields themselves sit in the header and the tables, which may have moved too
  fields.forEach((f, n) => {
    const p = places[n];
    if (p > 0) c.writeInt32LE(p - cutBefore(p), f - cutBefore(f));
  });
  c.writeInt32LE(c.length, 72); // studiohdr_t.length
  return c;
}
out = compact(out, Math.min(...ms.map((_, s) => msr.readInt32LE(msr.readInt32LE(168) + s * 176 + 124))));

// ---- read it all back: RepuHeavy's animations, MSR_Recon's everything else ----------------------------------
const os = K.sequences(out);
const fields = ["name", "fps", "frames", "loops", "activity", "actweight", "motiontype", "blends", "blendtype", "blendstart", "blendend"];
let worst = 0;
os.forEach((s, i) => {
  for (const f of fields) if (!same(s[f], rs[i][f])) fail(`${s.name}: ${f} is ${JSON.stringify(s[f])}, RepuHeavy's ${JSON.stringify(rs[i][f])}`);
  if (!same(K.events(out, i), K.events(rh, i))) fail(`${s.name}: its events are not RepuHeavy's`);
  for (let blend = 0; blend < s.blends; blend++) {
    const mine = K.readSequence(out, i, blend).frames, theirs = K.readSequence(rh, i, blend).frames;
    mine.forEach((frame, f) =>
      frame.forEach((v, bone) =>
        v.forEach((x, k) => {
          let d = Math.abs(x - theirs[f][toRh[bone]][k]);
          if (k >= 3) d = Math.abs(d - 2 * Math.PI * Math.round(d / (2 * Math.PI))); // a whole turn is the same angle
          worst = Math.max(worst, d);
        }),
      ),
    );
  }
});
// the meshes and pictures themselves (readMdl's offsets move as the file grows, which is not a change)
const meshesOf = (b) => {
  const m = K.readMdl(b);
  const tris = m.bodyparts.flatMap((part) => part.models.flatMap((model) => model.meshes.map((mesh) => K.readMesh(b, model, mesh))));
  const pics = m.textures.map((_, t) => {
    const { name, flags, width, height, pixels, palette } = K.textureOf(b, t);
    return [name, flags, width, height, Buffer.from(pixels).toString("base64"), Buffer.from(palette).toString("base64")];
  });
  return JSON.stringify([m.bones, m.bodyparts.map((p) => [p.name, p.base, p.models.map((x) => x.name)]), tris, pics]);
};
if (meshesOf(out) !== meshesOf(msr)) fail("the meshes or textures changed");
if (!same(K.hitboxes(out), K.hitboxes(msr)) || !same(K.attachments(out), K.attachments(msr)))
  fail("the hit boxes or attachments changed");
const checked = K.check(out);
const errors = checked.errors ?? [];
if (errors.length) fail("check: " + errors.join("; "));

mkdirSync(dirname(outPath), { recursive: true });
writeFileSync(outPath, out);
console.log(`${rs.length} animations copied from RepuHeavy, by bone name; the largest difference in any value: ${worst.toExponential(2)}`);
console.log(`combat_idle_low and crouch_idle now aim up and down; ${(checked.warnings ?? []).length} check warnings, no errors`);
console.log(`wrote ${outPath} (${out.length} bytes)`);
