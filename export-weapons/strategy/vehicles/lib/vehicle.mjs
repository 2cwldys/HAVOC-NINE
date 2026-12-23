// HAVOC 9 Strategy mode: the SMAK side of the vehicles' library. A vehicle's build script (vehicles/<name>/build/<name>.mjs) loads
// what its Blender script exported (lib/vehlib.py: <name>.obj, rig.json and the paints) and makes its .mdl files with this:
//
//   const V = await vehicle("tank");          // the folder vehicles/tank: its source/, work/ and rig.json
//   V.writeTextures();                        // the 8-bit BMPs into source/ (masked where the paint has holes)
//   V.model({ sequences, controllers, ... })  // the vehicle with every skin family; checked, written to ts/models/h9/strategy
//                                             // (extraBodyparts: more bodyparts after the body, each [0 nothing, 1 its parts])
//   V.wreck({ pose, attachments })            // the wreck: the parts it keeps, posed, in the burnt and the aged paints
//
// THE SKINS. paint = colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection; damage 0 whole, 1 damaged, 2 heavily damaged);
// paint 9 is burnt out. A tracked vehicle has three tread phases: skin = paint + 10 x phase (0..29); a wheeled one: skin = paint.
// Textures: the body's atlas once for each paint (ten), the track band once for each phase and once burnt; the track is shared by
// every colour and damage. The damaged, heavily damaged and burnt atlases are masked (flag 64): their torn plates are real holes.
import { readFileSync, writeFileSync, mkdirSync, existsSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const VEHICLES = join(HERE, "..");
export const ROOT = join(VEHICLES, "../../..");
export const OUT = process.env.VEH_OUT ?? join(VEHICLES, "../ts/models/h9/strategy"); // VEH_OUT: a build to look at first
const SMAK_DIR = [process.env.SMAK_DIR, join(ROOT, "SMAK"), "C:/GITStorage/smak"].find((p) => p && existsSync(join(p, "src/index.mjs")));
if (!SMAK_DIR) throw new Error("SMAK not found: set SMAK_DIR, or initialise the SMAK submodule");
export const K = await import(pathToFileURL(join(SMAK_DIR, "src/index.mjs")).href);
const { readObj, buildMdl, indexed, masked, unpng, unbmp, rgbOf, bmp, check } = K;

export const COLOURS = ["neutral", "msr", "ins"];
export const BURNT = 9;
/** The skin number for a colour (0..2), a damage (0..2) and a tread phase (0..2), or burnt (true). */
export const skinOf = ({ colour = 0, damage = 0, phase = 0, burnt = false }) => (burnt ? BURNT : colour + 3 * damage) + 10 * phase;
/** The body texture's name for paint 0..9. */
export const bodyName = (name, paint) => {
  if (paint === BURNT) return `${name}_burnt.bmp`;
  const colour = COLOURS[paint % 3], damage = Math.floor(paint / 3);
  if (!damage) return colour === "neutral" ? `${name}.bmp` : `${name}_${colour}.bmp`;
  return `${name}_${colour}_d${damage}.bmp`;
};
const paintPng = (paint) => (paint === BURNT ? "paint_burnt.png" : `paint_${COLOURS[paint % 3]}_${Math.floor(paint / 3)}.png`);

export async function vehicle(folder) {
  const DIR = join(VEHICLES, folder);
  const SRC = join(DIR, "source"), WORK = join(DIR, "work");
  const rig = JSON.parse(readFileSync(join(SRC, "rig.json"), "utf8"));
  const NAME = rig.name;
  const boneIndex = (name) => rig.bones.findIndex((b) => b.name === name);
  const worldOf = (name) => rig.bones[boneIndex(name)].at;
  const minus = (a, b) => a.map((v, k) => v - b[k]);
  const BONES = rig.bones.map((b) => ({
    name: b.name,
    parent: b.parent === null ? -1 : boneIndex(b.parent),
    pos: b.parent === null ? b.at : minus(b.at, worldOf(b.parent)),
    rot: [0, 0, 0],
  }));
  const BONE = Object.fromEntries(BONES.map((b, i) => [b.name, i]));
  const REST = BONES.map((b) => [...b.pos, 0, 0, 0]);
  const RAD = Math.PI / 180;
  const tracked = existsSync(join(WORK, "track_std_0.png")) || existsSync(join(SRC, `${NAME}_track.bmp`));

  // ---- textures: a paint with holes (alpha) becomes a masked texture
  const texOf = (png, name) => {
    // without the work folder (it is not in git): the 8-bit picture an earlier build left in source/, texel for texel the same
    if (!existsSync(join(WORK, png))) {
      const t = unbmp(readFileSync(join(SRC, name)));
      const holed = t.palette.length >= 768 && t.palette[765] === 24 && t.palette[766] === 21 && t.palette[767] === 18 && t.pixels.includes(255);
      return { name, width: t.width, height: t.height, pixels: t.pixels, palette: t.palette, flags: holed ? 64 : 0 };
    }
    const img = unpng(readFileSync(join(WORK, png)));
    let holes = 0;
    for (let i = 3; i < img.rgba.length; i += 4) if (img.rgba[i] < 128) holes++;
    // the hole's own colour (palette index 255) is a dark char, not the usual blue: filtered at a hole's edge, the engine blends it
    // into the texels beside the hole, and a dark edge reads as a burnt tear where blue would read as a fault
    return holes ? masked(img, name, [24, 21, 18]) : indexed(rgbOf(img), name);
  };
  const body = Array.from({ length: 10 }, (_, p) => texOf(paintPng(p), bodyName(NAME, p)));
  const track = tracked ? [0, 1, 2].map((ph) => texOf(`track_std_${ph}.png`, ph ? `${NAME}_track${ph}.bmp` : `${NAME}_track.bmp`)) : [];
  const trackBurnt = tracked ? texOf("track_burnt_0.png", `${NAME}_trackb.bmp`) : null;
  const aged = COLOURS.map((c) => (existsSync(join(WORK, `paint_aged_${c}.png`)) || existsSync(join(SRC, `${NAME}_wreck_${c}.bmp`)) ? texOf(`paint_aged_${c}.png`, `${NAME}_wreck_${c}.bmp`) : null));
  const writeTextures = () => {
    for (const t of [...body, ...track, trackBurnt, ...aged].filter(Boolean)) writeFileSync(join(SRC, t.name), bmp(t));
  };

  // ---- the shape, each part on its bone
  const obj = readObj(readFileSync(join(SRC, `${NAME}.obj`), "utf8"), { mtl: readFileSync(join(SRC, `${NAME}.mtl`), "utf8") });
  // rig.corner_bones (optional): { part: { axis, min, max, abs, bone } }: the part's corners whose coordinate on that axis (its size
  // when abs) is from min to max (either may be left out) hang from that bone instead, so the part stretches between two bones (a
  // suspension arm between the body and the wheel, a crewman's forearm between his shoulder and the gun's grips)
  const cornerBone = (rule, p, bone) => {
    if (!rule) return bone;
    const v = rule.abs ? Math.abs(p[rule.axis]) : p[rule.axis];
    return v >= (rule.min ?? -Infinity) && v <= (rule.max ?? Infinity) ? rule.bone : bone;
  };
  const partsOf = (keep) =>
    obj.groups
      .filter((g) => keep(g.object))
      .map((g) => {
        const info = rig.parts[g.object];
        if (!info) throw new Error(`${g.object}: not in rig.json`);
        const rule = rig.corner_bones?.[g.object];
        return { name: g.object, bone: info.bone, material: g.material, tris: g.tris.map((t) => t.map((c) => ({ ...c, bone: cornerBone(rule, c.p, info.bone) }))) };
      });
  const meshesOf = (parts, bodyTex, trackTex) =>
    [
      { texture: bodyTex, tris: parts.filter((p) => p.material === NAME).flatMap((p) => p.tris) },
      { texture: trackTex, tris: parts.filter((p) => p.material === `${NAME}_track`).flatMap((p) => p.tris) },
    ].filter((m) => m.tris.length);
  const hitboxesOf = (parts) =>
    BONES.map((b) => {
      const pts = parts.filter((p) => p.bone === b.name).flatMap((p) => p.tris.flat().map((c) => minus(c.p, worldOf(b.name))));
      if (!pts.length) return null;
      const min = [0, 1, 2].map((k) => Math.min(...pts.map((q) => q[k])));
      const max = [0, 1, 2].map((k) => Math.max(...pts.map((q) => q[k])));
      return { bone: b.name, group: 0, min, max };
    }).filter(Boolean);
  /** A frame from the rest pose and changes { bone: [dx, dy, dz, rx, ry, rz] } (degrees). */
  const frame = (changes = {}) =>
    REST.map((v, i) => {
      const c = changes[BONES[i].name];
      return c ? v.map((x, k) => x + (k < 3 ? c[k] : c[k] * RAD)) : [...v];
    });
  const attachmentsOf = (list) => list.map((a) => ({ name: a.name, bone: a.bone, pos: minus(a.at, worldOf(a.bone)) }));

  /** The skin families after the first: every paint, and for a tracked vehicle each again with the treads at phase 1 and 2. */
  const families = () => {
    const out = [];
    for (let phase = 0; phase < (tracked ? 3 : 1); phase++)
      for (let p = 0; p < 10; p++) {
        if (!phase && !p) continue;
        const fam = {};
        if (p) fam[body[0].name] = body[p];
        if (tracked) {
          const tr = p === BURNT ? trackBurnt : track[phase];
          if (tr !== track[0]) fam[track[0].name] = tr;
        }
        out.push(fam);
      }
    return out;
  };

  const write = (file, mdl, parts) => {
    mkdirSync(OUT, { recursive: true });
    const r = check(mdl, "goldsrc", { name: file, kind: "vehicles" });
    const n = parts.reduce((s, p) => s + p.tris.length, 0);
    writeFileSync(join(OUT, file), mdl);
    console.log(`${file}: ${n} triangles, ${mdl.length} bytes`);
    for (const f of r.facts) if (/form|textures|skin/i.test(f)) console.log(`  ${f}`);
    for (const w of r.warnings) console.log(`  WARN: ${w}`);
    for (const e of r.errors) console.log(`  ERROR: ${e}`);
    if (r.errors.length) process.exitCode = 1;
    return mdl;
  };

  /** The vehicle itself: every part but the wreck's own, every skin family, the rig's attachments (or `attachments`).
   *  extraBodyparts (optional): [{ name, keep: (part name) => true for its parts }]: bodyparts after the body (1, 2, ...), each of two
   *  submodels, 0 nothing and 1 its parts (an open vehicle's crew, shown only when the seat is taken); the body leaves them out. As
   *  GoldSrc numbers them, body = the sum of (submodel x 2 to the power of (bodypart - 1)) over the extra bodyparts.
   *  A bodypart with `instead: tris` is the other way round: 0 its parts, 1 these triangles (corners { p, uv, bone, n }) in `texture`
   *  (a track, whole or thrown). `burnt`: { name of such a texture: its picture in the burnt paint }.
   *  A bodypart with `models: [{ name, keep, texture, more: [{ texture, tris }] }]` has one submodel for each, 0 first (a load: empty, a
   *  third ...); its parts lie on `texture` (their material is the "_track" one, which vehlib leaves out of the body's atlas).
   *  `second`: the picture of the body's own parts of that material, where it is not a track. */
  const model = ({ sequences, controllers, attachments, file = `${NAME}.mdl`, extraBodyparts = [], burnt = {}, second = track[0] }) => {
    const keepOf = (b) => b.keep ?? ((name) => b.models.some((m) => m.keep(name)));
    const extra = (name) => extraBodyparts.some((b) => keepOf(b)(name));
    const parts = partsOf((name) => !(rig.wreck_only ?? []).includes(name) && !extra(name));
    const extraParts = extraBodyparts.map((b) => partsOf((name) => !(rig.wreck_only ?? []).includes(name) && keepOf(b)(name)));
    const choice = (b) => b.models.map((m) => ({ name: m.name, meshes: [...meshesOf(partsOf(m.keep), body[0], m.texture), ...(m.more ?? [])] }));
    const mdl = buildMdl({
      name: file,
      bones: BONES,
      bodyparts: [
        { name: "body", models: [{ name: NAME, meshes: meshesOf(parts, body[0], second) }] },
        ...extraBodyparts.map((b, i) => b.models ? { name: b.name, models: choice(b) } : b.instead ? {
          name: b.name,
          models: [{ name: `${NAME}_${b.name}`, meshes: meshesOf(extraParts[i], body[0], track[0]) }, { name: `${NAME}_${b.name}_off`, meshes: [{ texture: b.texture, tris: b.instead }] }],
        } : ({
          name: b.name,
          models: [{ name: `${b.name}_none`, meshes: [] }, { name: `${NAME}_${b.name}`, meshes: meshesOf(extraParts[i], body[0], track[0]) }],
        })),
      ],
      sequences,
      ownNormals: true,
      attachments: attachmentsOf(attachments ?? rig.attachments),
      controllers,
      hitboxes: hitboxesOf([...parts, ...extraBodyparts.flatMap((b, i) => (b.instead ? extraParts[i] : []))]),
      skins: families().map((f, i) => ((i + 1) % 10 === BURNT ? { ...f, ...burnt } : f)),
      quiet: true,
    });
    return write(file, mdl, [...parts, ...extraParts.flat(), ...extraBodyparts.filter((b) => b.instead).map((b) => ({ tris: b.instead }))]);
  };

  /** The wreck: the parts it keeps (less rig.wreck_drops, with rig.wreck_only), held in `pose`; skins 0 burnt, 1..3 aged per colour. */
  const wreck = ({ pose, attachments, sequences, file = `${NAME}_wreck.mdl`, keep = () => true, second = trackBurnt }) => {
    const parts = partsOf((name) => !(rig.wreck_drops ?? []).includes(name) && keep(name));
    const skins = aged.filter(Boolean).map((t) => ({ [body[BURNT].name]: t }));
    const mdl = buildMdl({
      name: file,
      bones: BONES,
      bodyparts: [{ name: "wreck", models: [{ name: file.replace(/\.mdl$/, ""), meshes: meshesOf(parts, body[BURNT], second) }] }],
      sequences: sequences ?? [{ name: "idle", fps: 10, loops: true, activity: 1, actweight: 1, frames: [pose, pose] }],
      ownNormals: true,
      attachments: attachmentsOf(attachments ?? []),
      hitboxes: hitboxesOf(parts),
      skins: skins.length ? skins : undefined,
      quiet: true,
    });
    return write(file, mdl, parts);
  };

  return { K, rig, NAME, DIR, SRC, WORK, OUT, BONES, BONE, REST, RAD, tracked, worldOf, minus, frame, partsOf, writeTextures, model, wreck, skinOf, track, trackBurnt, write };
}
