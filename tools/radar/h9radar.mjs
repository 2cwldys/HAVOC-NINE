#!/usr/bin/env node
// HAVOC 9 RADAR MAKER: a map's overview for the Strategy radar, the commander's minimap and the MAP tab, from the map itself.
//
//   node tools/radar/h9radar.mjs <map.bsp | map.map> [more maps] [options]        (or drop maps on radar.bat)
//
// Reads a compiled map (GoldSrc version 30, Xash3D's BSP2, big worlds) or its source (.map, Valve 220 or the standard format) and
// writes the three files the game wants, beside the map unless --out says elsewhere:
//
//   <map>.spr            the overview as the game loads it: an IDSP v2 sprite, one 8-bit frame of 256 colours, north up
//   <map>.txt            its place in the world: "edge <units>" (half the square's side) and, when the square is not round the
//                        world's origin, "centre <x> <y>" (docs\STRATEGY.txt 15.9)
//   <map>_overview.png   the same picture in full colour, to look at
//
// --install copies the .spr and .txt into <game>\gfx\overviews, where client.dll looks for them.
//
// The picture is the map seen from straight above: for each point the highest surface that faces up (tool textures, sky and
// triggers left out), coloured from its texture (the map's own textures, else the WADs its worldspawn names, else a colour from the
// texture's name), lit by the map's baked light, with relief shading, the sun's shadows of walls and roofs, faint height contours and
// water drawn as water. Node 18 or later and nothing else: no packages, no network.
//
// THE TRANSFORM (client.dll h9_strategy_calc.h OverviewUV): u = (x - cx + edge) / (2 edge), v = (cy + edge - y) / (2 edge), u and v
// from the picture's top-left corner, (cx, cy) the centre (0, 0 when the .txt has no centre line).
import fs from "node:fs";
import path from "node:path";
import zlib from "node:zlib";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const DARK = [14, 10, 24]; // the radar's back (client.dll h9_strategy_draw.h Look::dark): the void and the faded border
export const FADE = 0.06; // the share of the side over which the sprite's edge fades into DARK (as tools/strategy/overview_sprite.py)
const SIZES = [256, 512, 1024, 2048];

// ---- small helpers --------------------------------------------------------------------------------------------------------------------
const clamp = (v, a, b) => (v < a ? a : v > b ? b : v);
const smooth = (a, b, v) => { const t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
const cstr = (buf, at, len) => { let e = at; while (e < at + len && buf[e]) e++; return buf.toString("latin1", at, e); };
const texKey = (name) => String(name).toLowerCase().replace(/^.*[\\/]/, "");

// ---- entities (the BSP's entity lump and a .map's key lines share this) ----------------------------------------------------------------
/** The entities of a BSP's entity text: [{ key: value }] in order. */
export function parseEntities(text) {
  const out = [];
  let cur = null, key = null;
  for (const m of text.matchAll(/\{|\}|"([^"]*)"/g)) {
    if (m[0] === "{") { cur = {}; key = null; }
    else if (m[0] === "}") { if (cur) out.push(cur); cur = null; }
    else if (cur) { if (key === null) key = m[1]; else { if (!(key in cur)) cur[key] = m[1]; key = null; } }
  }
  return out;
}
const vec3 = (s) => { const v = String(s ?? "").trim().split(/\s+/).map(Number); return v.length >= 3 && v.every(Number.isFinite) ? v.slice(0, 3) : [0, 0, 0]; };

// ---- what is drawn ----------------------------------------------------------------------------------------------------------------------
// Textures that never show: the compilers' tools, sky, triggers.
const SKIP_TEX = /^(sky|clip|clipbevel|clipbevelbrush|origin|null|nodraw|aaatrigger|trigger|hint|skip|bevel|bevelbrush|solidhint|splitface|noclip|enemyclip|playerclip|monsterclip|black_hidden|contentempty|contentwater|translucent_hidden)$/;
export const skipTexture = (name) => SKIP_TEX.test(texKey(name)) || /^(tools\/|common\/)/i.test(name);
export const waterTexture = (name) => /^[!*]/.test(texKey(name)) && !/lava|slime/.test(texKey(name));
export const liquidTexture = (name) => /^[!*]/.test(texKey(name));
// Brush entities that are never seen from above (volumes, zones, ladders); every other brush entity is drawn.
const HIDDEN_CLASS = /^(trigger_|func_ladder$|func_buyzone$|func_bomb_target$|func_hostage_rescue$|func_escapezone$|func_vip_safetyzone$|func_friction$|func_monsterclip$|func_clip|func_nobuild|func_mortar_field$|game_zone_player$|env_bubbles$|func_ts_|func_tank|info_|light|ambient_|func_illusionary_hidden$|func_weaponcheck$|func_traincontrols$)/;
/** Whether a brush entity shows from above: not a volume, not invisible (its render mode and amount). */
export function entityShown(ent) {
  const cls = String(ent.classname ?? "").toLowerCase();
  if (cls === "worldspawn") return true;
  if (HIDDEN_CLASS.test(cls)) return false;
  const mode = Number(ent.rendermode ?? 0), amt = Number(ent.renderamt ?? 0); // the engine's default amount is 0: unseen in modes 1 to 3
  if (mode === 5) return false; // additive: light beams, glows
  if ((mode === 1 || mode === 2 || mode === 3) && amt < 100) return false; // see-through glass and the invisible
  return true;
}

/** A brush entity that is water: func_water, or a func_illusionary whose skin makes it a liquid (-3 water, -4 slime, -5 lava). */
const liquidEntity = (e) => /^func_water$/i.test(e.classname ?? "") || (/^func_illusionary$/i.test(e.classname ?? "") && [-3, -4, -5].includes(Number(e.skin)));

// ---- BSP ------------------------------------------------------------------------------------------------------------------------------
export const BSP2_VERSION = 0x32505342; // the letters BSP2 read as one little-endian number (Xash3D FWGS QBSP2_VERSION)
const XASH_EXTRA = 0x48534158; // "XASH": Xash's extra header after the fifteen lumps of a version 30 map
const L_ENT = 0, L_PLANES = 1, L_TEX = 2, L_VERTS = 3, L_TEXINFO = 6, L_FACES = 7, L_LIGHT = 8, L_CLIP = 9, L_EDGES = 12, L_SURFEDGES = 13, L_MODELS = 14;

/** A compiled map read: { format, entities, planes, verts, edges, surfedges, faces, texinfo, textures, light, models, faceinfo }. */
export function readBsp(buf) {
  if (buf.length < 124) throw new Error("too short to be a compiled map");
  const version = buf.readInt32LE(0);
  const bsp2 = version === BSP2_VERSION;
  if (!bsp2 && version !== 30) {
    const id = buf.toString("latin1", 0, 4);
    throw new Error(version === 29 ? "a Quake 1 map (version 29): only GoldSrc (30) and Xash3D's BSP2 are read" : `not a GoldSrc map (version ${/^[A-Z0-9]{4}$/.test(id) ? id : version})`);
  }
  const lump = (i) => ({ ofs: buf.readInt32LE(4 + i * 8), len: buf.readInt32LE(8 + i * 8) });
  const L = Array.from({ length: 15 }, (_, i) => lump(i));
  const looksEnt = (l) => l.len > 0 && l.ofs >= 0 && l.ofs < buf.length && buf[l.ofs] === 0x7b; // "{"
  if (!bsp2 && !looksEnt(L[0]) && looksEnt(L[1])) [L[0], L[1]] = [L[1], L[0]]; // Blue Shift's swapped lumps
  for (const [i, l] of L.entries()) if (l.ofs < 0 || l.len < 0 || l.ofs + l.len > buf.length) throw new Error(`lump ${i} runs past the end of the file (cut short?)`);
  const ent = L[L_ENT];
  const entities = parseEntities(buf.toString("latin1", ent.ofs, ent.ofs + ent.len).replace(/\0[\s\S]*$/, ""));

  const P = L[L_PLANES], nPlanes = (P.len / 20) | 0, planes = new Float32Array(nPlanes * 4);
  for (let i = 0; i < nPlanes; i++) for (let k = 0; k < 4; k++) planes[i * 4 + k] = buf.readFloatLE(P.ofs + i * 20 + k * 4);
  const V = L[L_VERTS], nV = (V.len / 12) | 0, verts = new Float32Array(nV * 3);
  for (let i = 0; i < nV * 3; i++) verts[i] = buf.readFloatLE(V.ofs + i * 4);
  const E = L[L_EDGES], es = bsp2 ? 8 : 4, nE = (E.len / es) | 0, edges = new Uint32Array(nE * 2);
  for (let i = 0; i < nE; i++) {
    edges[i * 2] = bsp2 ? buf.readUInt32LE(E.ofs + i * 8) : buf.readUInt16LE(E.ofs + i * 4);
    edges[i * 2 + 1] = bsp2 ? buf.readUInt32LE(E.ofs + i * 8 + 4) : buf.readUInt16LE(E.ofs + i * 4 + 2);
  }
  const S = L[L_SURFEDGES], nS = (S.len / 4) | 0, surfedges = new Int32Array(nS);
  for (let i = 0; i < nS; i++) surfedges[i] = buf.readInt32LE(S.ofs + i * 4);
  const F = L[L_FACES], fs_ = bsp2 ? 28 : 20, nF = (F.len / fs_) | 0, faces = [];
  for (let i = 0; i < nF; i++) {
    const o = F.ofs + i * fs_;
    faces.push(bsp2
      ? { plane: buf.readInt32LE(o), side: buf.readInt32LE(o + 4), first: buf.readInt32LE(o + 8), num: buf.readInt32LE(o + 12), texinfo: buf.readInt32LE(o + 16), styles: [...buf.subarray(o + 20, o + 24)], lightofs: buf.readInt32LE(o + 24) }
      : { plane: buf.readUInt16LE(o), side: buf.readInt16LE(o + 2), first: buf.readInt32LE(o + 4), num: buf.readInt16LE(o + 8), texinfo: buf.readInt16LE(o + 10), styles: [...buf.subarray(o + 12, o + 16)], lightofs: buf.readInt32LE(o + 16) });
  }
  const T = L[L_TEXINFO], nT = (T.len / 40) | 0, texinfo = [];
  for (let i = 0; i < nT; i++) {
    const o = T.ofs + i * 40, v = [];
    for (let k = 0; k < 8; k++) v.push(buf.readFloatLE(o + k * 4));
    texinfo.push({ s: v.slice(0, 4), t: v.slice(4, 8), miptex: buf.readInt32LE(o + 32), flags: buf.readInt16LE(o + 36), faceinfo: buf.readInt16LE(o + 38) });
  }
  const X = L[L_TEX], textures = [];
  if (X.len >= 4) {
    const n = buf.readInt32LE(X.ofs);
    for (let i = 0; i < n && 4 + i * 4 < X.len; i++) {
      const off = buf.readInt32LE(X.ofs + 4 + i * 4);
      if (off < 0 || off + 40 > X.len) { textures.push({ name: "", absent: true }); continue; }
      textures.push(readMiptex(buf, X.ofs + off, X.ofs + X.len));
    }
  }
  const M = L[L_MODELS], nM = (M.len / 64) | 0, models = [];
  for (let i = 0; i < nM; i++) {
    const o = M.ofs + i * 64, f = (k) => buf.readFloatLE(o + k * 4);
    models.push({ mins: [f(0), f(1), f(2)], maxs: [f(3), f(4), f(5)], hull1: buf.readInt32LE(o + 40), first: buf.readInt32LE(o + 56), num: buf.readInt32LE(o + 60) });
  }
  // the clip hulls' tree (where a standing player fits): plane, then the children (a number under 0 is the contents)
  const C = L[L_CLIP], cs = bsp2 ? 12 : 8, nC = (C.len / cs) | 0, clipnodes = new Int32Array(nC * 3);
  for (let i = 0; i < nC; i++) {
    const o = C.ofs + i * cs;
    clipnodes[i * 3] = buf.readInt32LE(o);
    clipnodes[i * 3 + 1] = bsp2 ? buf.readInt32LE(o + 4) : buf.readInt16LE(o + 4);
    clipnodes[i * 3 + 2] = bsp2 ? buf.readInt32LE(o + 8) : buf.readInt16LE(o + 6);
  }
  // Xash's extra header (bsp30ext): per-face lightmap steps (dfaceinfo_t.texture_step), reached through texinfo.faceinfo
  let faceinfo = null;
  if (!bsp2 && buf.length >= 124 + 8 + 12 * 8 && buf.readInt32LE(124) === XASH_EXTRA) {
    const ofs = buf.readInt32LE(132 + 8), len = buf.readInt32LE(132 + 12); // lumps[1], LUMP_FACEINFO
    if (len > 0 && ofs > 0 && ofs + len <= buf.length) {
      faceinfo = [];
      for (let i = 0; i < ((len / 24) | 0); i++) faceinfo.push({ step: buf.readUInt16LE(ofs + i * 24 + 16) });
    }
  }
  const LI = L[L_LIGHT];
  return { format: bsp2 ? "BSP2" : "v30", entities, planes, verts, edges, surfedges, faces, texinfo, textures, models, faceinfo, clipnodes, xashExt: faceinfo !== null || (!bsp2 && buf.length >= 128 && buf.readInt32LE(124) === XASH_EXTRA), light: buf.subarray(LI.ofs, LI.ofs + LI.len) };
}

/** A miptex_t (in a BSP's texture lump or a WAD3 lump): { name, w, h, mips: [4 x Uint8Array] | null, pal: 768 bytes | null }. */
export function readMiptex(buf, at, end = buf.length) {
  const name = cstr(buf, at, 16), w = buf.readUInt32LE(at + 16), h = buf.readUInt32LE(at + 20);
  const offs = [0, 1, 2, 3].map((k) => buf.readUInt32LE(at + 24 + k * 4));
  if (!offs[0] || w === 0 || h === 0 || w > 8192 || h > 8192) return { name, w, h, mips: null, pal: null };
  const mips = [];
  for (let k = 0; k < 4; k++) {
    const mw = Math.max(1, w >> k), mh = Math.max(1, h >> k), o = at + offs[k];
    if (o + mw * mh > end) return { name, w, h, mips: null, pal: null };
    mips.push(buf.subarray(o, o + mw * mh));
  }
  const p = at + offs[3] + Math.max(1, w >> 3) * Math.max(1, h >> 3);
  if (p + 2 + 768 > end) return { name, w, h, mips: null, pal: null };
  return { name, w, h, mips, pal: buf.subarray(p + 2, p + 2 + 768) };
}

/**
 * What a standing player's hull (hull 1) finds at a point: -2 solid (inside a wall, a clip brush, beyond the map's edge), -1 empty, -3 water
 * and so on. Null when the map's clip tree is not there or not readable (a Xash bsp30ext map may number it otherwise).
 */
export function playerHull(bsp) {
  const { clipnodes, planes } = bsp, n = clipnodes.length / 3, np = planes.length / 4, head = bsp.models[0]?.hull1 ?? -1;
  if (!n || head < 0 || head >= n || bsp.xashExt) return null;
  for (let i = 0; i < n; i++) {
    const p = clipnodes[i * 3], a = clipnodes[i * 3 + 1], b = clipnodes[i * 3 + 2];
    if (p < 0 || p >= np || a >= n || b >= n || a < -15 || b < -15) return null;
  }
  return (x, y, z) => {
    let node = head;
    for (let guard = 0; node >= 0 && guard < 4096; guard++) {
      const o = clipnodes[node * 3] * 4, d = planes[o] * x + planes[o + 1] * y + planes[o + 2] * z - planes[o + 3];
      node = d >= 0 ? clipnodes[node * 3 + 1] : clipnodes[node * 3 + 2];
    }
    return node < 0 ? node : -2;
  };
}

// The lightmap's step (units a light sample) and bytes a sample: a GoldSrc map's are 16 and 3. A BSP2 or a Xash map may differ and the
// file does not say, so the candidates are tried against the light lump: the right one's blocks fit it exactly.
function lightLayout(bsp, faceSt) {
  const tries = [[16, 3], [16, 1], [8, 3], [32, 3], [4, 3], [64, 3], [8, 1], [32, 1]];
  let best = null;
  for (const [step, samples] of tries) {
    const seen = new Set();
    let total = 0, past = 0;
    for (let i = 0; i < bsp.faces.length; i++) {
      const f = bsp.faces[i], st = faceSt[i];
      if (f.lightofs < 0 || !st) continue;
      const nst = f.styles.filter((s) => s !== 255).length;
      if (!nst) continue;
      const fstep = st.step || step;
      const w = Math.ceil(st.maxS / fstep) - Math.floor(st.minS / fstep) + 1, h = Math.ceil(st.maxT / fstep) - Math.floor(st.minT / fstep) + 1;
      const block = w * h * nst * samples;
      if (f.lightofs + block > bsp.light.length) past++;
      if (!seen.has(f.lightofs)) { seen.add(f.lightofs); total += block; }
    }
    const score = past * 1e9 + Math.abs(bsp.light.length - total);
    if (!best || score < best.score) best = { step, samples, score, past };
  }
  return best;
}

/** The surfaces a BSP shows from above, and what the map wants from WADs. */
function bspSurfaces(bsp, opt, log) {
  const { planes, verts, edges, surfedges, texinfo, textures } = bsp;
  // which models are drawn, and where: the world, and each shown brush entity at its origin
  const drawn = new Map([[0, { off: [0, 0, 0], water: false }]]);
  let hiddenEnts = 0;
  for (const e of bsp.entities) {
    const m = /^\*(\d+)$/.exec(e.model ?? "");
    if (!m || +m[1] === 0 || +m[1] >= bsp.models.length) continue;
    if (!entityShown(e)) { hiddenEnts++; continue; }
    drawn.set(+m[1], { off: vec3(e.origin), water: liquidEntity(e) });
  }
  // every face's texture-space extent (the lightmap needs it)
  const faceSt = new Array(bsp.faces.length);
  const polyOf = (f) => {
    const pts = [];
    for (let k = 0; k < f.num; k++) {
      const se = surfedges[f.first + k], v = se >= 0 ? edges[se * 2] : edges[-se * 2 + 1];
      pts.push(verts[v * 3], verts[v * 3 + 1], verts[v * 3 + 2]);
    }
    return pts;
  };
  for (let i = 0; i < bsp.faces.length; i++) {
    const f = bsp.faces[i], ti = texinfo[f.texinfo];
    if (!ti || f.num < 3 || f.first < 0 || f.first + f.num > surfedges.length) continue;
    const pts = polyOf(f);
    let minS = Infinity, maxS = -Infinity, minT = Infinity, maxT = -Infinity;
    for (let k = 0; k < pts.length; k += 3) {
      const s = pts[k] * ti.s[0] + pts[k + 1] * ti.s[1] + pts[k + 2] * ti.s[2] + ti.s[3];
      const t = pts[k] * ti.t[0] + pts[k + 1] * ti.t[1] + pts[k + 2] * ti.t[2] + ti.t[3];
      minS = Math.min(minS, s); maxS = Math.max(maxS, s); minT = Math.min(minT, t); maxT = Math.max(maxT, t);
    }
    const fi = bsp.faceinfo && ti.faceinfo >= 0 ? bsp.faceinfo[ti.faceinfo] : null;
    faceSt[i] = { pts, minS, maxS, minT, maxT, step: fi?.step || 0 };
  }
  const lay = bsp.light.length ? lightLayout(bsp, faceSt) : null;
  if (lay && lay.past) log(`  light: ${lay.past} faces' light does not fit the light lump; those are drawn unlit`);
  const surfaces = [];
  let skipped = 0;
  for (const [mi, { off, water: entWater }] of drawn) {
    const mdl = bsp.models[mi];
    for (let i = mdl.first; i < mdl.first + mdl.num && i < bsp.faces.length; i++) {
      const f = bsp.faces[i], st = faceSt[i], ti = texinfo[f.texinfo];
      if (!st || !ti) continue;
      const tex = textures[ti.miptex] ?? { name: "" };
      if (skipTexture(tex.name)) { skipped++; continue; }
      let nx = planes[f.plane * 4], ny = planes[f.plane * 4 + 1], nz = planes[f.plane * 4 + 2], d = planes[f.plane * 4 + 3];
      if (f.side) { nx = -nx; ny = -ny; nz = -nz; d = -d; }
      d += nx * off[0] + ny * off[1] + nz * off[2];
      const pts = Float64Array.from(st.pts);
      for (let k = 0; k < pts.length; k += 3) { pts[k] += off[0]; pts[k + 1] += off[1]; pts[k + 2] += off[2]; }
      let light = null;
      if (lay) {
        const nst = f.styles.filter((s) => s !== 255).length, step = st.step || lay.step;
        if (f.lightofs >= 0 && nst && f.styles[0] !== 255) {
          const s0 = Math.floor(st.minS / step), t0 = Math.floor(st.minT / step);
          const w = Math.ceil(st.maxS / step) - s0 + 1, h = Math.ceil(st.maxT / step) - t0 + 1;
          if (f.lightofs + w * h * lay.samples <= bsp.light.length) light = { ofs: f.lightofs, w, h, s0, t0, step, samples: lay.samples };
        }
      }
      // s and t of a point moved by the entity's origin: the texinfo is the model's own
      const s = [...ti.s], t = [...ti.t];
      s[3] -= s[0] * off[0] + s[1] * off[1] + s[2] * off[2];
      t[3] -= t[0] * off[0] + t[1] * off[1] + t[2] * off[2];
      const kind = entWater || waterTexture(tex.name) ? "water" : "solid";
      surfaces.push({ pts, n: [nx, ny, nz], d, tex: texKey(tex.name), s, t, light, kind, model: mi });
    }
  }
  log(`  ${bsp.format} map: ${bsp.faces.length} faces, ${drawn.size - 1} brush entities drawn${hiddenEnts ? `, ${hiddenEnts} hidden (triggers, zones, invisible)` : ""}, ${skipped} tool or sky faces left out` +
    (lay ? `; light ${lay.step} units a sample${lay.samples === 1 ? " (grey)" : ""}` : "; no baked light"));
  const ws = bsp.entities.find((e) => (e.classname ?? "").toLowerCase() === "worldspawn") ?? bsp.entities[0] ?? {};
  const embedded = new Map();
  for (const t of textures) if (t.mips) embedded.set(texKey(t.name), t);
  return { surfaces, embedded, wads: String(ws.wad ?? ""), light: bsp.light, entities: bsp.entities, hull: playerHull(bsp) };
}

// ---- .map ------------------------------------------------------------------------------------------------------------------------------
/** A .map's entities: [{ keys: {k: v}, brushes: [[{ pts: [p1, p2, p3], tex, s: [x, y, z, off], t: [...], valve }]] }]. */
export function parseMap(text) {
  const ents = [];
  let depth = 0, ent = null, brush = null, lineNo = 0, odd = 0;
  for (const raw of text.split(/\r?\n/)) {
    lineNo++;
    const t = raw.replace(/^\s+|\s+$/g, "");
    if (!t || t.startsWith("//")) continue;
    if (t === "{") {
      depth++;
      if (depth === 1) { ent = { keys: {}, brushes: [] }; ents.push(ent); }
      else if (depth === 2) { brush = []; ent?.brushes.push(brush); }
      continue;
    }
    if (t === "}") { depth = Math.max(0, depth - 1); if (depth === 1) brush = null; continue; }
    if (depth === 1 && t[0] === '"') {
      const m = /^"([^"]*)"\s+"([^"]*)"/.exec(t);
      if (m && !(m[1] in ent.keys)) ent.keys[m[1]] = m[2];
      continue;
    }
    if (depth >= 2 && t[0] === "(" && brush) {
      const f = parseFace(t);
      if (f) brush.push(f); else odd++;
      continue;
    }
    if (depth >= 2) odd++; // patches, brushDef: other games' formats
  }
  if (depth !== 0) throw new Error(`the .map's braces do not close (${depth} open at the end)`);
  return Object.assign(ents, { odd });
}
function parseFace(line) {
  const m = /^\(([^)]*)\)\s*\(([^)]*)\)\s*\(([^)]*)\)\s*(\S+)\s*(.*)$/.exec(line);
  if (!m) return null;
  const pts = [m[1], m[2], m[3]].map((s) => s.trim().split(/\s+/).map(Number));
  if (pts.some((p) => p.length < 3 || p.some((v) => !Number.isFinite(v)))) return null;
  const tex = m[4], rest = m[5];
  const v = /^\[([^\]]*)\]\s*\[([^\]]*)\]\s*(.*)$/.exec(rest);
  if (v) {
    const U = v[1].trim().split(/\s+/).map(Number), W = v[2].trim().split(/\s+/).map(Number), r = v[3].trim().split(/\s+/).map(Number);
    return { pts, tex, valve: true, U, V: W, rot: r[0] || 0, sx: r[1] || 1, sy: r[2] || 1 };
  }
  const r = rest.trim().split(/\s+/).map(Number);
  return { pts, tex, valve: false, xoff: r[0] || 0, yoff: r[1] || 0, rot: r[2] || 0, sx: r[3] || 1, sy: r[4] || 1 };
}
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
/** A .map face's plane, its normal facing out of the brush (qbsp's: (p0 - p1) x (p2 - p1)). Null for three points in a line. */
export function planeFromPoints(p0, p1, p2) {
  const n = cross(sub(p0, p1), sub(p2, p1)), l = Math.hypot(...n);
  if (l < 1e-9) return null;
  const u = [n[0] / l, n[1] / l, n[2] / l];
  return { n: u, d: dot(u, p1) };
}
// the standard format's texture axes (qbsp's baseaxis: the plane's nearest axis, then its S and T)
const BASE_AXIS = [
  [[0, 0, 1], [1, 0, 0], [0, -1, 0]], [[0, 0, -1], [1, 0, 0], [0, -1, 0]],
  [[1, 0, 0], [0, 1, 0], [0, 0, -1]], [[-1, 0, 0], [0, 1, 0], [0, 0, -1]],
  [[0, 1, 0], [1, 0, 0], [0, 0, -1]], [[0, -1, 0], [1, 0, 0], [0, 0, -1]],
];
/** A .map face's texture vectors as a BSP's texinfo has them: s = p . S + S[3]. */
export function mapTexVecs(face, normal) {
  if (face.valve) {
    return { s: [face.U[0] / face.sx, face.U[1] / face.sx, face.U[2] / face.sx, face.U[3] || 0], t: [face.V[0] / face.sy, face.V[1] / face.sy, face.V[2] / face.sy, face.V[3] || 0] };
  }
  let best = 0, bd = -Infinity;
  for (let i = 0; i < 6; i++) { const d = dot(normal, BASE_AXIS[i][0]); if (d > bd) { bd = d; best = i; } }
  const vecs = [[...BASE_AXIS[best][1]], [...BASE_AXIS[best][2]]];
  const a = (face.rot * Math.PI) / 180, sn = Math.sin(a), cs = Math.cos(a);
  const sv = vecs[0][0] ? 0 : vecs[0][1] ? 1 : 2, tv = vecs[1][0] ? 0 : vecs[1][1] ? 1 : 2;
  for (const v of vecs) { const ns = cs * v[sv] - sn * v[tv], nt = sn * v[sv] + cs * v[tv]; v[sv] = ns; v[tv] = nt; }
  const sx = face.sx || 1, sy = face.sy || 1;
  return { s: [vecs[0][0] / sx, vecs[0][1] / sx, vecs[0][2] / sx, face.xoff], t: [vecs[1][0] / sy, vecs[1][1] / sy, vecs[1][2] / sy, face.yoff] };
}
/** A brush's faces as polygons: each face's plane clipped by every other one. [{ face, plane, pts: [[x, y, z]...] }]. */
export function brushPolygons(brush) {
  const planes = brush.map((f) => planeFromPoints(...f.pts));
  const out = [];
  const BIG = 1 << 20;
  for (let i = 0; i < brush.length; i++) {
    const p = planes[i];
    if (!p) continue;
    // a huge square on the plane
    const n = p.n, up = Math.abs(n[2]) > 0.9 ? [1, 0, 0] : [0, 0, 1];
    let a = cross(up, n); const al = Math.hypot(...a); a = a.map((v) => v / al);
    const b = cross(n, a), c = n.map((v) => v * p.d);
    let poly = [[1, 1], [-1, 1], [-1, -1], [1, -1]].map(([u, v]) => [c[0] + (a[0] * u + b[0] * v) * BIG, c[1] + (a[1] * u + b[1] * v) * BIG, c[2] + (a[2] * u + b[2] * v) * BIG]);
    for (let j = 0; j < brush.length && poly.length >= 3; j++) {
      if (j === i || !planes[j]) continue;
      const q = planes[j];
      if (dot(q.n, n) > 0.99999 && Math.abs(q.d - p.d) < 1e-3) continue; // the same plane twice
      poly = clipPoly(poly, q.n, q.d);
    }
    if (poly.length >= 3) out.push({ face: brush[i], plane: p, pts: poly });
  }
  return out;
}
/** The part of a polygon behind a plane (n . x <= d). */
export function clipPoly(poly, n, d, eps = 0.01) {
  const out = [], m = poly.length;
  for (let k = 0; k < m; k++) {
    const A = poly[k], B = poly[(k + 1) % m], da = dot(n, A) - d, db = dot(n, B) - d;
    if (da <= eps) out.push(A);
    if ((da < -eps && db > eps) || (da > eps && db < -eps)) {
      const t = da / (da - db);
      out.push([A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * t, A[2] + (B[2] - A[2]) * t]);
    }
  }
  return out;
}
function mapSurfaces(ents, log) {
  const surfaces = [];
  let brushes = 0, skipped = 0, hidden = 0;
  for (const e of ents) {
    if (!e.brushes.length) continue;
    if (!entityShown(e.keys)) { hidden++; continue; }
    const entWater = liquidEntity(e.keys);
    for (const br of e.brushes) {
      if (br.length < 4) continue;
      brushes++;
      if (br.some((f) => texKey(f.tex) === "origin") && br.every((f) => /^(origin|clip|null|skip)$/i.test(texKey(f.tex)))) continue;
      for (const { face, plane, pts } of brushPolygons(br)) {
        if (skipTexture(face.tex)) { skipped++; continue; }
        const flat = Float64Array.from(pts.flat()), tv = mapTexVecs(face, plane.n);
        const kind = entWater || waterTexture(face.tex) ? "water" : "solid";
        surfaces.push({ pts: flat, n: plane.n, d: plane.d, tex: texKey(face.tex), s: tv.s, t: tv.t, light: null, kind, model: e.keys.classname === "worldspawn" ? 0 : 1 });
      }
    }
  }
  log(`  .map: ${ents.length} entities, ${brushes} brushes${hidden ? `, ${hidden} brush entities hidden (triggers, zones, invisible)` : ""}, ${skipped} tool or sky faces left out${ents.odd ? `, ${ents.odd} lines not understood (patches?)` : ""}`);
  const ws = ents.find((e) => (e.keys.classname ?? "").toLowerCase() === "worldspawn")?.keys ?? {};
  return { surfaces, embedded: new Map(), wads: String(ws.wad ?? ""), light: null, entities: ents.map((e) => e.keys) };
}

// ---- WADs and colours ------------------------------------------------------------------------------------------------------------------
/** A WAD3's miptex lumps by lower-case name: Map(name -> { file, pos, size }). */
export function wadDirectory(file) {
  const fd = fs.openSync(file, "r");
  try {
    const head = Buffer.alloc(12);
    fs.readSync(fd, head, 0, 12, 0);
    const id = head.toString("latin1", 0, 4);
    if (id !== "WAD3" && id !== "WAD2") return new Map();
    const n = head.readInt32LE(4), at = head.readInt32LE(8), dir = Buffer.alloc(n * 32);
    fs.readSync(fd, dir, 0, dir.length, at);
    const out = new Map();
    for (let i = 0; i < n; i++) {
      const o = i * 32, type = dir[o + 12], comp = dir[o + 13];
      if (comp || (type !== 0x43 && type !== 0x40)) continue;
      out.set(cstr(dir, o + 16, 16).toLowerCase(), { file, pos: dir.readInt32LE(o), size: dir.readInt32LE(o + 4) });
    }
    return out;
  } finally { fs.closeSync(fd); }
}
function loadWadTexture(e) {
  const fd = fs.openSync(e.file, "r");
  try { const b = Buffer.alloc(e.size); fs.readSync(fd, b, 0, e.size, e.pos); return readMiptex(b, 0, b.length); } finally { fs.closeSync(fd); }
}
// The folders WADs are looked for in: beside the map, its mod (a map in <mod>\maps), valve beside the mod, the game this tool sits in
function wadFolders(input, extra) {
  const dir = path.dirname(path.resolve(input)), out = [];
  const add = (p) => { if (p && fs.existsSync(p) && fs.statSync(p).isDirectory() && !out.includes(path.resolve(p))) out.push(path.resolve(p)); };
  for (const e of extra) add(e);
  add(dir);
  if (path.basename(dir).toLowerCase() === "maps") { add(path.dirname(dir)); add(path.join(path.dirname(path.dirname(dir)), "valve")); }
  add(path.dirname(dir));
  const repoGame = path.resolve(HERE, "..", "..", "H9XASH");
  add(path.join(repoGame, "ts")); add(path.join(repoGame, "valve"));
  return out;
}
function findTextures(names, wadsKey, input, extraWads, log) {
  const want = new Set(names), found = new Map(), extraFiles = [], extraDirs = [];
  for (const w of extraWads) (fs.existsSync(w) && fs.statSync(w).isDirectory() ? extraDirs : extraFiles).push(w);
  const folders = wadFolders(input, extraDirs);
  const listed = wadsKey.split(";").map((s) => s.trim()).filter(Boolean).map((s) => s.replace(/^.*[\\/]/, "").toLowerCase());
  const files = [...extraFiles];
  const missingWads = [];
  for (const w of listed) {
    let hit = null;
    for (const f of folders) {
      const p = fs.readdirSync(f).find((x) => x.toLowerCase() === w);
      if (p) { hit = path.join(f, p); break; }
    }
    if (hit) files.push(hit); else missingWads.push(w);
  }
  const take = (file) => {
    let dir;
    try { dir = wadDirectory(file); } catch { return; }
    for (const name of want) if (!found.has(name) && dir.has(name)) {
      try { const t = loadWadTexture(dir.get(name)); if (t.mips) found.set(name, t); } catch { /* a bad lump: the colour by name stands in */ }
    }
  };
  for (const f of files) take(f);
  // still missing: every other WAD in those folders (a .map's wad key often names another PC's paths)
  if ([...want].some((n) => !found.has(n))) {
    for (const f of folders) for (const x of fs.readdirSync(f)) if (/\.wad$/i.test(x) && !files.some((y) => path.resolve(y) === path.join(f, x))) take(path.join(f, x));
  }
  if (missingWads.length) log(`  WADs not found: ${missingWads.join(", ")} (their textures are coloured by name)`);
  return found;
}
/** A colour for a texture known by name only. */
export function colourByName(name) {
  const n = texKey(name).replace(/^[{!*~]|^[+-][0-9a-j]/, "");
  const rules = [
    [/lava/, [196, 84, 24]], [/slime|toxic|sludge/, [104, 140, 44]], [/water|wave|river|lake|sea|pool/, [44, 92, 132]],
    [/grass|moss|leaf|leaves|bush|hedge|foliage|tree|lawn|turf|green/, [84, 118, 58]], [/sand|desert|dune|beach|dust/, [194, 170, 122]],
    [/dirt|mud|soil|ground|earth|gravel|path/, [122, 100, 74]], [/snow|ice|frost/, [222, 228, 236]],
    [/road|asphalt|tarmac|street|highway|blacktop/, [76, 76, 80]], [/concrete|cement|crete|pave|sidewalk|curb|plaster/, [148, 146, 140]],
    [/brick/, [144, 78, 60]], [/roof|shingle|tile/, [128, 72, 58]], [/wood|plank|crate|board|parquet|bark/, [128, 94, 62]],
    [/rust/, [138, 80, 50]], [/metal|steel|iron|grate|plate|alum|pipe|vent/, [116, 120, 126]], [/rock|stone|cliff|cave|rubble|boulder|granite|marble/, [118, 110, 102]],
    [/carpet|rug/, [118, 62, 62]], [/glass|window/, [150, 178, 196]], [/floor|flr/, [138, 130, 120]], [/wall/, [140, 134, 126]],
  ];
  for (const [re, c] of rules) if (re.test(n)) return c;
  let h = 2166136261;
  for (const ch of n) h = Math.imul(h ^ ch.charCodeAt(0), 16777619);
  const hue = ((h >>> 0) % 360) / 60, s = 0.18, l = 0.5, c = (1 - Math.abs(2 * l - 1)) * s, x = c * (1 - Math.abs((hue % 2) - 1)), m = l - c / 2;
  const [r, g, b] = hue < 1 ? [c, x, 0] : hue < 2 ? [x, c, 0] : hue < 3 ? [0, c, x] : hue < 4 ? [0, x, c] : hue < 5 ? [x, 0, c] : [c, 0, x];
  return [Math.round((r + m) * 255), Math.round((g + m) * 255), Math.round((b + m) * 255)];
}
/** A texture made ready to sample: { avg, mips (rgb per mip), w, h, alpha (index 255 a hole: "{" textures) }. */
function prepTexture(name, t) {
  if (!t?.mips) return { avg: colourByName(name), mips: null, w: 0, h: 0, alpha: false };
  const alpha = name.startsWith("{");
  const mips = [];
  let sr = 0, sg = 0, sb = 0, sn = 0;
  for (let k = 0; k < 4; k++) {
    const idx = t.mips[k], rgb = new Uint8Array(idx.length * 4);
    for (let i = 0; i < idx.length; i++) {
      const p = idx[i] * 3;
      rgb[i * 4] = t.pal[p]; rgb[i * 4 + 1] = t.pal[p + 1]; rgb[i * 4 + 2] = t.pal[p + 2]; rgb[i * 4 + 3] = alpha && idx[i] === 255 ? 0 : 255;
      if (k === 2 && rgb[i * 4 + 3]) { sr += rgb[i * 4]; sg += rgb[i * 4 + 1]; sb += rgb[i * 4 + 2]; sn++; }
    }
    mips.push(rgb);
  }
  return { avg: sn ? [sr / sn, sg / sn, sb / sn] : colourByName(name), mips, w: t.w, h: t.h, alpha };
}

// ---- where the map is -------------------------------------------------------------------------------------------------------------------
/**
 * The square to draw: the extent of the surfaces seen from above, less small far-off parts (spectator boxes, test rooms) unless keepAll,
 * squared round its middle with a margin. { cx, cy, edge, box: [x0, y0, x1, y1], dropped }.
 */
export function playBounds(surfaces, { keepAll = false, margin = null, keepShare = 0.04 } = {}) {
  let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
  for (const s of surfaces) for (let k = 0; k < s.pts.length; k += 3) {
    const x = s.pts[k], y = s.pts[k + 1];
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
  }
  if (!Number.isFinite(x0)) throw new Error("nothing in this map faces up to be seen from above");
  const dropped = [];
  if (!keepAll && surfaces.length > 3) {
    const G = 192, cell = Math.max(x1 - x0, y1 - y0, 64) / G, gw = Math.ceil((x1 - x0) / cell) + 1, gh = Math.ceil((y1 - y0) / cell) + 1;
    const occ = new Uint8Array(gw * gh);
    const mark = (gx, gy) => { if (gx >= 0 && gy >= 0 && gx < gw && gy < gh) occ[gy * gw + gx] = 1; };
    for (const s of surfaces) {
      const n = s.pts.length / 3, xs = new Float64Array(n), ys = new Float64Array(n);
      for (let k = 0; k < n; k++) { xs[k] = (s.pts[k * 3] - x0) / cell; ys[k] = (s.pts[k * 3 + 1] - y0) / cell; mark(Math.floor(xs[k]), Math.floor(ys[k])); }
      scanPoly(xs, ys, n, gw, gh, (j, i0, i1) => { for (let i = i0; i <= i1; i++) occ[j * gw + i] = 1; });
    }
    // parts: occupied cells joined across one empty cell
    const lab = new Int32Array(gw * gh).fill(-1), parts = [];
    for (let c = 0; c < occ.length; c++) {
      if (!occ[c] || lab[c] >= 0) continue;
      const id = parts.length, part = { cells: 0, bx0: Infinity, by0: Infinity, bx1: -Infinity, by1: -Infinity }, stack = [c];
      lab[c] = id;
      while (stack.length) {
        const q = stack.pop(), qx = q % gw, qy = (q / gw) | 0;
        part.cells++;
        part.bx0 = Math.min(part.bx0, qx); part.bx1 = Math.max(part.bx1, qx); part.by0 = Math.min(part.by0, qy); part.by1 = Math.max(part.by1, qy);
        for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) {
          const nx = qx + dx, ny = qy + dy;
          if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
          const r = ny * gw + nx;
          if (occ[r] && lab[r] < 0) { lab[r] = id; stack.push(r); }
        }
      }
      parts.push(part);
    }
    const big = Math.max(...parts.map((p) => p.cells));
    const kept = parts.filter((p) => p.cells >= big * keepShare);
    for (const p of parts) if (!kept.includes(p)) dropped.push({ x: Math.round(x0 + ((p.bx0 + p.bx1 + 1) / 2) * cell), y: Math.round(y0 + ((p.by0 + p.by1 + 1) / 2) * cell), size: Math.round(Math.max(p.bx1 - p.bx0 + 1, p.by1 - p.by0 + 1) * cell) });
    if (dropped.length) {
      const nx0 = x0 + Math.min(...kept.map((p) => p.bx0)) * cell, nx1 = x0 + (Math.max(...kept.map((p) => p.bx1)) + 1) * cell;
      const ny0 = y0 + Math.min(...kept.map((p) => p.by0)) * cell, ny1 = y0 + (Math.max(...kept.map((p) => p.by1)) + 1) * cell;
      [x0, x1, y0, y1] = [Math.max(x0, nx0), Math.min(x1, nx1), Math.max(y0, ny0), Math.min(y1, ny1)];
    }
  }
  return { ...squareOf([x0, y0, x1, y1], margin), dropped };
}
/** The square round a box: its middle (on a step of 8 units) and half its side with a margin (default: room for the faded border). */
export function squareOf([x0, y0, x1, y1], margin = null) {
  const half = Math.max(x1 - x0, y1 - y0) / 2;
  const edge = Math.ceil(margin === null ? half / (1 - 1.6 * FADE) + 32 : half + margin);
  return { cx: Math.round((x0 + x1) / 2 / 8) * 8, cy: Math.round((y0 + y1) / 2 / 8) * 8, edge, box: [x0, y0, x1, y1].map(Math.round) };
}

/**
 * The box of the ground players can reach (a compiled map): from the spawn points, over every place where a standing player fits above
 * the highest surface (the player hull: walls, clip brushes and the map's edge stop him). The scenery round a map (the cliffs beyond its
 * clip walls, a skybox's shell) is left out so. Null when it cannot be told (no hull, no spawn point, too little reached).
 */
export function reachableBox(surfaces, hull, entities, [x0, y0, x1, y1]) {
  if (!hull) return null;
  const G = 512, cell = Math.max(x1 - x0, y1 - y0, 64) / G, gw = Math.ceil((x1 - x0) / cell) + 1, gh = Math.ceil((y1 - y0) / cell) + 1;
  const top = new Float32Array(gw * gh).fill(-Infinity);
  for (const s of surfaces) {
    const [nx, ny, nz] = s.n;
    if (nz <= 0.02) continue;
    const n = s.pts.length / 3, xs = new Float64Array(n), ys = new Float64Array(n);
    let z0 = Infinity, z1 = -Infinity;
    for (let k = 0; k < n; k++) { xs[k] = (s.pts[k * 3] - x0) / cell; ys[k] = (s.pts[k * 3 + 1] - y0) / cell; z0 = Math.min(z0, s.pts[k * 3 + 2]); z1 = Math.max(z1, s.pts[k * 3 + 2]); }
    scanPoly(xs, ys, n, gw, gh, (j, i0, i1) => {
      const y = y0 + (j + 0.5) * cell;
      for (let i = i0; i <= i1; i++) { const z = clamp((s.d - nx * (x0 + (i + 0.5) * cell) - ny * y) / nz, z0, z1); if (z > top[j * gw + i]) top[j * gw + i] = z; }
    });
  }
  const pass = new Uint8Array(gw * gh);
  for (let j = 0; j < gh; j++) for (let i = 0; i < gw; i++) {
    const t = top[j * gw + i];
    if (t > -Infinity && hull(x0 + (i + 0.5) * cell, y0 + (j + 0.5) * cell, t + 40) !== -2) pass[j * gw + i] = 1;
  }
  const seen = new Uint8Array(gw * gh), stack = [];
  for (const e of entities) {
    if (!/^info_player_|^info_ts_|spawn/i.test(e.classname ?? "") || e.origin === undefined) continue;
    const [ex, ey] = vec3(e.origin), ci = Math.floor((ex - x0) / cell), cj = Math.floor((ey - y0) / cell);
    search: for (let r = 0; r <= 3; r++) for (let dj = -r; dj <= r; dj++) for (let di = -r; di <= r; di++) {
      const i = ci + di, j = cj + dj;
      if (i < 0 || j < 0 || i >= gw || j >= gh || !pass[j * gw + i]) continue;
      if (!seen[j * gw + i]) { seen[j * gw + i] = 1; stack.push(j * gw + i); }
      break search;
    }
  }
  if (!stack.length) return null;
  let bx0 = Infinity, by0 = Infinity, bx1 = -Infinity, by1 = -Infinity, count = 0;
  while (stack.length) {
    const c = stack.pop(), i = c % gw, j = (c / gw) | 0;
    count++;
    if (i < bx0) bx0 = i; if (i > bx1) bx1 = i; if (j < by0) by0 = j; if (j > by1) by1 = j;
    for (let dj = -1; dj <= 1; dj++) for (let di = -1; di <= 1; di++) {
      const a = i + di, b = j + dj;
      if (a < 0 || b < 0 || a >= gw || b >= gh) continue;
      const q = b * gw + a;
      if (pass[q] && !seen[q]) { seen[q] = 1; stack.push(q); }
    }
  }
  if (count < 16) return null;
  return [x0 + (bx0 - 1) * cell, y0 + (by0 - 1) * cell, x0 + (bx1 + 2) * cell, y0 + (by1 + 2) * cell].map(Math.round);
}

/** The spans of grid cells (centres at i + 0.5) inside a convex polygon given in grid units: cb(row, first, last). */
export function scanPoly(xs, ys, n, gw, gh, cb) {
  let ymin = Infinity, ymax = -Infinity;
  for (let k = 0; k < n; k++) { if (ys[k] < ymin) ymin = ys[k]; if (ys[k] > ymax) ymax = ys[k]; }
  const j0 = Math.max(0, Math.ceil(ymin - 0.5)), j1 = Math.min(gh - 1, Math.floor(ymax - 0.5));
  for (let j = j0; j <= j1; j++) {
    const yc = j + 0.5;
    let xl = Infinity, xr = -Infinity;
    for (let k = 0; k < n; k++) {
      const k2 = k + 1 === n ? 0 : k + 1, ya = ys[k], yb = ys[k2];
      if ((ya <= yc && yb > yc) || (yb <= yc && ya > yc)) {
        const x = xs[k] + ((yc - ya) / (yb - ya)) * (xs[k2] - xs[k]);
        if (x < xl) xl = x; if (x > xr) xr = x;
      }
    }
    if (xl > xr) continue;
    const i0 = Math.max(0, Math.ceil(xl - 0.5)), i1 = Math.min(gw - 1, Math.ceil(xr - 0.5) - 1);
    if (i0 <= i1) cb(j, i0, i1);
  }
}

/** The client's transform (h9_strategy_calc.h OverviewUV): a world point's place on the picture, 0..1 from the top-left. */
export function overviewUV(x, y, { cx = 0, cy = 0, edge }) {
  return [(x - cx + edge) / (2 * edge), (cy + edge - y) / (2 * edge)];
}

// ---- the picture -----------------------------------------------------------------------------------------------------------------------
const SUN = (() => { const v = [-0.5, 0.66, 0.56], l = Math.hypot(...v); return v.map((c) => c / l); })(); // from the north-west, high

/** The overview in full colour: { rgb (W x W x 3, Uint8Array), cover (0..1 a pixel), stats }. */
export function render(surfaces, textures, light, view, opt = {}) {
  const W = opt.size ?? 1024, SS = opt.ss ?? 2, N = W * SS, style = opt.style ?? "terrain";
  const { cx, cy, edge } = view, X0 = cx - edge, Y1 = cy + edge, step = (2 * edge) / N, px = (2 * edge) / W;
  const zmax = opt.zmax ?? Infinity, zmin = opt.zmin ?? -Infinity, useLight = !!light && opt.light !== false && style !== "tactical";
  const zTop = new Float32Array(N * N).fill(-Infinity), fTop = new Int32Array(N * N).fill(-1);
  const zWat = new Float32Array(N * N).fill(-Infinity), fWat = new Int32Array(N * N).fill(-1);
  const texOf = surfaces.map((s) => textures.get(s.tex));
  // 1. the highest surface over every sample (water kept apart, to lay over what is under it)
  for (let si = 0; si < surfaces.length; si++) {
    const s = surfaces[si], [nx, ny, nz] = s.n;
    if (nz <= 0.02) continue; // faces that do not look up
    const n = s.pts.length / 3, xs = new Float64Array(n), ys = new Float64Array(n);
    let fz0 = Infinity, fz1 = -Infinity;
    for (let k = 0; k < n; k++) {
      xs[k] = (s.pts[k * 3] - X0) / step; ys[k] = (Y1 - s.pts[k * 3 + 1]) / step;
      fz0 = Math.min(fz0, s.pts[k * 3 + 2]); fz1 = Math.max(fz1, s.pts[k * 3 + 2]);
    }
    if (fz0 > zmax || fz1 < zmin) continue;
    const water = s.kind === "water", zb = water ? zWat : zTop, fb = water ? fWat : fTop, tx = texOf[si];
    const holes = tx?.alpha ? tx : null;
    scanPoly(xs, ys, n, N, N, (j, i0, i1) => {
      const y = Y1 - (j + 0.5) * step;
      for (let i = i0; i <= i1; i++) {
        const x = X0 + (i + 0.5) * step;
        let z = (s.d - nx * x - ny * y) / nz;
        z = z < fz0 ? fz0 : z > fz1 ? fz1 : z;
        if (z > zmax || z < zmin) continue;
        const o = j * N + i;
        if (z <= zb[o]) continue;
        if (holes && sampleTex(holes, s, x, y, z, 0)[3] === 0) continue;
        zb[o] = z; fb[o] = si;
      }
    });
  }
  // 2. each sample's colour: its texture (detail as fine as the pixel allows, else the texture's mean), its light, water over it
  const acc = new Float32Array(W * W * 3), cov = new Float32Array(W * W), zs = new Float32Array(W * W), zhi = new Float32Array(W * W).fill(-Infinity);
  const tpx = new Int32Array(W * W).fill(-1); // the texture under each pixel (its last sample): a faint line where it changes
  const mipOf = surfaces.map((s) => {
    const sl = Math.hypot(s.s[0], s.s[1]), tl = Math.hypot(s.t[0], s.t[1]); // texels a unit, seen from above
    const lg = Math.log2(Math.max(sl, tl, 1e-6) * step);
    return lg <= 3.25 ? clamp(Math.floor(lg + 0.5), 0, 3) : -1; // -1: finer than mip 3 can show: the mean colour
  });
  const lightAt = (s, x, y, z, out) => {
    const L = s.light, sv = x * s.s[0] + y * s.s[1] + z * s.s[2] + s.s[3], tv = x * s.t[0] + y * s.t[1] + z * s.t[2] + s.t[3];
    const u = clamp(sv / L.step - L.s0, 0, L.w - 1), v = clamp(tv / L.step - L.t0, 0, L.h - 1), u0 = Math.floor(u), v0 = Math.floor(v);
    const u1 = Math.min(u0 + 1, L.w - 1), v1 = Math.min(v0 + 1, L.h - 1), fu = u - u0, fv = v - v0, sp = L.samples;
    for (let c = 0; c < 3; c++) {
      const ch = sp === 3 ? c : 0, g = (uu, vv) => light[L.ofs + (vv * L.w + uu) * sp + ch];
      out[c] = (g(u0, v0) * (1 - fu) + g(u1, v0) * fu) * (1 - fv) + (g(u0, v1) * (1 - fu) + g(u1, v1) * fu) * fv;
    }
  };
  const lt = [0, 0, 0], WATER = [34, 86, 124];
  // the textures pushed apart: each sample moves further along its texture's own difference from the map's usual colour (by area), so
  // a road, gravel or a pad reads against the sand round it while the texture's detail stays
  const texId = new Map(), surfTex = new Int32Array(surfaces.length);
  surfaces.forEach((s, i) => { if (!texId.has(s.tex)) texId.set(s.tex, texId.size); surfTex[i] = texId.get(s.tex); });
  const area = new Float64Array(texId.size);
  for (let o = 0; o < N * N; o++) if (fTop[o] >= 0) area[surfTex[fTop[o]]]++;
  const MEAN = [0, 0, 0];
  let tot = 0;
  for (const [name, id] of texId) { const a = textures.get(name)?.avg ?? colourByName(name); tot += area[id]; for (let k = 0; k < 3; k++) MEAN[k] += a[k] * area[id]; }
  for (let k = 0; k < 3; k++) MEAN[k] = tot ? MEAN[k] / tot : 128;
  const PUSH = style === "tactical" ? 0.9 : 0.55;
  const colourAt = (si, x, y, z, out) => {
    const s = surfaces[si], tx = texOf[si] ?? { avg: colourByName(s.tex), mips: null };
    let c;
    if (style === "tactical" || !tx.mips || mipOf[si] < 0) c = tx.avg;
    else { c = sampleTex(tx, s, x, y, z, mipOf[si]); if (c[3] === 0) c = tx.avg; }
    let r = c[0] + (tx.avg[0] - MEAN[0]) * PUSH, g = c[1] + (tx.avg[1] - MEAN[1]) * PUSH, b = c[2] + (tx.avg[2] - MEAN[2]) * PUSH;
    r = r < 0 ? 0 : r; g = g < 0 ? 0 : g; b = b < 0 ? 0 : b;
    if (style === "tactical") { const m = (r + g + b) / 3; r = m + (r - m) * 0.6; g = m + (g - m) * 0.6; b = m + (b - m) * 0.6; }
    if (useLight && s.light) {
      lightAt(s, x, y, z, lt);
      for (let k = 0; k < 3; k++) { const f = 0.28 + 0.72 * Math.min(1.3, Math.pow(lt[k] / 255, 0.6) * 1.18); if (k === 0) r *= f; else if (k === 1) g *= f; else b *= f; }
    }
    out[0] = r; out[1] = g; out[2] = b;
  };
  const col = [0, 0, 0], wcol = [0, 0, 0];
  for (let j = 0; j < N; j++) {
    const y = Y1 - (j + 0.5) * step, oy = ((j / SS) | 0) * W;
    for (let i = 0; i < N; i++) {
      const o = j * N + i, ft = fTop[o], fw = fWat[o];
      if (ft < 0 && fw < 0) continue;
      const x = X0 + (i + 0.5) * step, po = oy + ((i / SS) | 0);
      let z;
      if (ft >= 0) { z = zTop[o]; colourAt(ft, x, y, z, col); } else { z = -Infinity; col[0] = col[1] = col[2] = 0; }
      if (fw >= 0 && zWat[o] > z) {
        const s = surfaces[fw], tx = texOf[fw], tint = tx?.avg ?? colourByName(s.tex), liquid = waterTexture(s.tex) || s.kind === "water";
        const base = liquid ? WATER : tint;
        for (let k = 0; k < 3; k++) wcol[k] = base[k] * 0.7 + tint[k] * 0.3;
        if (style === "tactical") { wcol[0] = 40; wcol[1] = 110; wcol[2] = 170; }
        const depth = ft >= 0 ? zWat[o] - z : 1e9, a = ft >= 0 ? 0.55 + 0.4 * smooth(0, 192, depth) : 1;
        for (let k = 0; k < 3; k++) col[k] = col[k] * (1 - a) + wcol[k] * a;
        z = zWat[o];
      }
      acc[po * 3] += col[0]; acc[po * 3 + 1] += col[1]; acc[po * 3 + 2] += col[2];
      cov[po]++; zs[po] += z; if (z > zhi[po]) zhi[po] = z;
      tpx[po] = fw >= 0 && zWat[o] >= z ? -2 : surfTex[ft];
    }
  }
  const S2 = SS * SS, zf = new Float32Array(W * W).fill(NaN);
  const heights = [];
  for (let p = 0; p < W * W; p++) if (cov[p]) { zf[p] = zs[p] / cov[p]; if ((p & 7) === 0) heights.push(zf[p]); }
  heights.sort((a, b) => a - b);
  const q = (f) => heights.length ? heights[Math.min(heights.length - 1, Math.floor(f * heights.length))] : 0;
  const z05 = q(0.05), z95 = q(0.95), zrange = Math.max(64, z95 - z05);
  // 3. relief, shadows, contours and outlines, made from the heights at the picture's own pixels
  const Z = (i, j, own) => { if (i < 0 || j < 0 || i >= W || j >= W) return own; const v = zf[j * W + i]; return v === v ? v : own; };
  // the relief is lit from heights smoothed over about 120 units, so coarse terrain does not show its triangles; walls keep their edges
  const zsm = smoothHeights(zf, W, clamp(Math.round(120 / px), 0, 3));
  const ZS = (i, j, own) => { if (i < 0 || j < 0 || i >= W || j >= W) return own; const v = zsm[j * W + i]; return v === v ? v : own; };
  const ZH = (i, j) => (i < 0 || j < 0 || i >= W || j >= W ? -Infinity : zhi[j * W + i]);
  const tanSun = SUN[2] / Math.hypot(SUN[0], SUN[1]), sdx = SUN[0] / Math.hypot(SUN[0], SUN[1]), sdy = -SUN[1] / Math.hypot(SUN[0], SUN[1]); // in pixels, rows grow south
  const reach = Math.min(Math.ceil((q(1) - q(0)) / (px * tanSun)) + 1, 256);
  const shadow = new Float32Array(W * W);
  if (opt.shadows !== false) {
    for (let j = 0; j < W; j++) for (let i = 0; i < W; i++) {
      const p = j * W + i;
      if (!cov[p]) continue;
      const h = zhi[p] + 6;
      for (let k = 1; k <= reach; k++) {
        const qi = Math.round(i + sdx * k), qj = Math.round(j + sdy * k);
        if (qi < 0 || qj < 0 || qi >= W || qj >= W) break;
        if (ZH(qi, qj) > h + k * px * tanSun) { shadow[p] = 1; break; }
      }
    }
  }
  const soft = blur3(shadow, W);
  const interval = opt.contour ?? niceStep(zrange / 9);
  const rgb = new Uint8Array(W * W * 3), cover = new Float32Array(W * W);
  const EX = style === "tactical" ? 1.5 : 2.2, cap = 2.5 * px;
  const lum = [];
  const lin = new Float32Array(W * W * 3);
  for (let j = 0; j < W; j++) for (let i = 0; i < W; i++) {
    const p = j * W + i;
    if (!cov[p]) continue;
    const z = zf[p], zm = zsm[p];
    const d = (a, b) => clamp(a - b, -cap, cap);
    const dzx = (d(ZS(i + 1, j, zm), zm) + d(zm, ZS(i - 1, j, zm))) / (2 * px), dzy = (d(ZS(i, j - 1, zm), zm) + d(zm, ZS(i, j + 1, zm))) / (2 * px); // dz/dx, dz/dy (north up)
    const nl = Math.hypot(dzx * EX, dzy * EX, 1), n0 = (-dzx * EX) / nl, n1 = (-dzy * EX) / nl, n2 = 1 / nl;
    let f = 0.5 + 0.62 * Math.max(0, n0 * SUN[0] + n1 * SUN[1] + n2 * SUN[2]) - 0.1 * (1 - n2);
    const h01 = clamp((z - z05) / zrange, -0.2, 1.2);
    f *= style === "tactical" ? 0.72 + 0.5 * h01 : 0.88 + 0.24 * h01;
    f *= 1 - (style === "tactical" ? 0.25 : 0.34) * soft[p];
    // a wall's foot: a neighbour much higher
    let rise = 0;
    for (const [a, b] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const v = Z(i + a, j + b, z); if (v - z > rise) rise = v - z; }
    if (rise > 40) f *= style === "tactical" ? 0.45 : 0.72;
    // where one texture meets another on the same level: a road's edge, a pad's rim
    else if (tpx[p] >= 0) {
      for (const [a, b] of [[1, 0], [0, 1]]) {
        const i2 = i + a, j2 = j + b;
        if (i2 >= W || j2 >= W) continue;
        const t2 = tpx[j2 * W + i2];
        if (t2 !== -1 && t2 !== tpx[p]) { f *= style === "tactical" ? 0.7 : 0.86; break; }
      }
    }
    // a faint line where the ground crosses a multiple of the contour step, where it is not a wall
    const band = Math.floor(z / interval);
    for (const [a, b] of [[1, 0], [0, 1]]) {
      const v = Z(i + a, j + b, z);
      if (Math.floor(v / interval) !== band && Math.abs(v - z) < interval) { f *= style === "tactical" ? 0.8 : 0.9; break; }
    }
    const c = cov[p];
    for (let k = 0; k < 3; k++) lin[p * 3 + k] = (acc[p * 3 + k] / c) * f;
    cover[p] = c / S2;
    if ((p & 3) === 0) lum.push(0.3 * lin[p * 3] + 0.59 * lin[p * 3 + 1] + 0.11 * lin[p * 3 + 2]);
  }
  // 4. exposure: a dark map (night, indoors) is brought up so it reads, a bright one is left
  lum.sort((a, b) => a - b);
  const l90 = lum.length ? lum[Math.floor(lum.length * 0.9)] : 200, gain = clamp(205 / Math.max(1, l90), 0.9, 2.2);
  for (let p = 0; p < W * W; p++) {
    const a = cover[p];
    for (let k = 0; k < 3; k++) rgb[p * 3 + k] = Math.round(clamp(lin[p * 3 + k] * gain, 0, 255) * a + DARK[k] * (1 - a));
  }
  return { rgb, cover, stats: { heights: [Math.round(q(0)), Math.round(q(1))], contour: interval, gain: +gain.toFixed(2), unitsPerPixel: +px.toFixed(2) } };
}
function sampleTex(tx, s, x, y, z, mip) {
  const sv = x * s.s[0] + y * s.s[1] + z * s.s[2] + s.s[3], tv = x * s.t[0] + y * s.t[1] + z * s.t[2] + s.t[3];
  const m = Math.max(0, mip), w = Math.max(1, tx.w >> m), h = Math.max(1, tx.h >> m);
  let u = Math.floor(sv / (1 << m)) % w, v = Math.floor(tv / (1 << m)) % h;
  if (u < 0) u += w; if (v < 0) v += h;
  const o = (v * w + u) * 4, d = tx.mips[m];
  return [d[o], d[o + 1], d[o + 2], d[o + 3]];
}
function smoothHeights(z, W, r) {
  if (r < 1) return z;
  let cur = z;
  for (let pass = 0; pass < 2; pass++) for (const horiz of [true, false]) {
    const out = new Float32Array(W * W);
    for (let j = 0; j < W; j++) for (let i = 0; i < W; i++) {
      const own = cur[j * W + i];
      if (own !== own) { out[j * W + i] = NaN; continue; }
      let s = 0, n = 0;
      for (let k = -r; k <= r; k++) {
        const a = horiz ? i + k : i, b = horiz ? j : j + k;
        if (a < 0 || b < 0 || a >= W || b >= W) continue;
        const v = cur[b * W + a];
        if (v === v) { s += v; n++; }
      }
      out[j * W + i] = s / n;
    }
    cur = out;
  }
  return cur;
}
function blur3(src, W) {
  const out = new Float32Array(src.length);
  for (let j = 0; j < W; j++) for (let i = 0; i < W; i++) {
    let s = 0, n = 0;
    for (let b = -1; b <= 1; b++) for (let a = -1; a <= 1; a++) { const x = i + a, y = j + b; if (x >= 0 && y >= 0 && x < W && y < W) { s += src[y * W + x]; n++; } }
    out[j * W + i] = s / n;
  }
  return out;
}
const niceStep = (v) => { const e = 10 ** Math.floor(Math.log10(Math.max(v, 1))), m = v / e; return Math.max(32, (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * e); };

/** The sprite's picture: the outer band faded into the radar's dark, as tools/strategy/overview_sprite.py does. */
export function fadeEdges(rgb, W) {
  const out = new Uint8Array(rgb), band = Math.max(1, W * FADE);
  for (let j = 0; j < W; j++) for (let i = 0; i < W; i++) {
    const d = Math.min(i, j, W - 1 - i, W - 1 - j) + 0.5, a = smooth(0, band * 1.4, d), o = (j * W + i) * 3;
    for (let k = 0; k < 3; k++) out[o + k] = Math.round(out[o + k] * a + DARK[k] * (1 - a));
  }
  return out;
}

// ---- 256 colours -----------------------------------------------------------------------------------------------------------------------
/** Median cut over a 5-bit histogram, refined by k-means, then Floyd-Steinberg: { pal (768 bytes), idx (one byte a pixel) }. */
export function quantize(rgb, W, H) {
  const NB = 32768, cnt = new Float64Array(NB), sr = new Float64Array(NB), sg = new Float64Array(NB), sb = new Float64Array(NB);
  for (let p = 0; p < W * H; p++) {
    const r = rgb[p * 3], g = rgb[p * 3 + 1], b = rgb[p * 3 + 2], k = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
    cnt[k]++; sr[k] += r; sg[k] += g; sb[k] += b;
  }
  const bins = [];
  for (let k = 0; k < NB; k++) if (cnt[k]) bins.push(k);
  const mean = (k, ch) => (ch === 0 ? sr[k] : ch === 1 ? sg[k] : sb[k]) / cnt[k];
  const boxOf = (list) => {
    const lo = [255, 255, 255], hi = [0, 0, 0];
    let n = 0;
    for (const k of list) { n += cnt[k]; for (let c = 0; c < 3; c++) { const v = mean(k, c); if (v < lo[c]) lo[c] = v; if (v > hi[c]) hi[c] = v; } }
    const r = [hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]], ch = r[0] >= r[1] && r[0] >= r[2] ? 0 : r[1] >= r[2] ? 1 : 2;
    return { list, n, ch, score: list.length > 1 ? n * r[ch] * r[ch] : -1 };
  };
  let boxes = [boxOf(bins)];
  while (boxes.length < 256) {
    let bi = -1, bs = 0;
    for (let i = 0; i < boxes.length; i++) if (boxes[i].score > bs) { bs = boxes[i].score; bi = i; }
    if (bi < 0) break;
    const b = boxes[bi], ch = b.ch, list = [...b.list].sort((x, y) => mean(x, ch) - mean(y, ch));
    let acc = 0, cut = 1;
    for (let i = 0; i < list.length - 1; i++) { acc += cnt[list[i]]; if (acc >= b.n / 2) { cut = i + 1; break; } }
    boxes.splice(bi, 1, boxOf(list.slice(0, cut)), boxOf(list.slice(cut)));
  }
  let pal = boxes.map((b) => { let n = 0, r = 0, g = 0, bl = 0; for (const k of b.list) { n += cnt[k]; r += sr[k]; g += sg[k]; bl += sb[k]; } return [r / n, g / n, bl / n]; });
  for (let it = 0; it < 4; it++) { // k-means over the bins
    const acc = pal.map(() => [0, 0, 0, 0]);
    for (const k of bins) {
      const r = mean(k, 0), g = mean(k, 1), b = mean(k, 2);
      let bi = 0, bd = Infinity;
      for (let i = 0; i < pal.length; i++) { const dr = r - pal[i][0], dg = g - pal[i][1], db = b - pal[i][2], d = dr * dr + dg * dg + db * db; if (d < bd) { bd = d; bi = i; } }
      const a = acc[bi]; a[0] += sr[k]; a[1] += sg[k]; a[2] += sb[k]; a[3] += cnt[k];
    }
    pal = pal.map((p, i) => (acc[i][3] ? [acc[i][0] / acc[i][3], acc[i][1] / acc[i][3], acc[i][2] / acc[i][3]] : p));
  }
  const P = pal.map((p) => p.map((v) => clamp(Math.round(v), 0, 255)));
  while (P.length < 256) P.push([0, 0, 0]);
  const cache = new Int16Array(1 << 18).fill(-1);
  const nearest = (r, g, b) => {
    const key = ((r >> 2) << 12) | ((g >> 2) << 6) | (b >> 2);
    if (cache[key] >= 0) return cache[key];
    let bi = 0, bd = Infinity;
    for (let i = 0; i < pal.length; i++) { const dr = r - P[i][0], dg = g - P[i][1], db = b - P[i][2], d = dr * dr + dg * dg + db * db; if (d < bd) { bd = d; bi = i; } }
    return (cache[key] = bi);
  };
  const err = new Float32Array((W + 2) * 3 * 2), idx = new Uint8Array(W * H);
  for (let y = 0; y < H; y++) {
    const cur = (y & 1) * (W + 2) * 3, nxt = ((y + 1) & 1) * (W + 2) * 3;
    err.fill(0, nxt, nxt + (W + 2) * 3);
    const ltr = (y & 1) === 0;
    for (let n = 0; n < W; n++) {
      const x = ltr ? n : W - 1 - n, p = y * W + x, e = cur + (x + 1) * 3, dir = ltr ? 1 : -1;
      const r = clamp(Math.round(rgb[p * 3] + err[e]), 0, 255), g = clamp(Math.round(rgb[p * 3 + 1] + err[e + 1]), 0, 255), b = clamp(Math.round(rgb[p * 3 + 2] + err[e + 2]), 0, 255);
      const k = nearest(r, g, b);
      idx[p] = k;
      const er = [r - P[k][0], g - P[k][1], b - P[k][2]];
      for (let c = 0; c < 3; c++) {
        const v = er[c] * 0.85;
        err[e + dir * 3 + c] += (v * 7) / 16;
        err[nxt + (x + 1 - dir) * 3 + c] += (v * 3) / 16;
        err[nxt + (x + 1) * 3 + c] += (v * 5) / 16;
        err[nxt + (x + 1 + dir) * 3 + c] += v / 16;
      }
    }
  }
  return { pal: Uint8Array.from(P.flat()), idx };
}

// ---- files -----------------------------------------------------------------------------------------------------------------------------
/** An IDSP v2 sprite of one 8-bit frame: type 2 (parallel), texture format 0 (normal), as tools/strategy/overview_sprite.py writes. */
export function encodeSprite(W, H, pal, idx) {
  const head = Buffer.alloc(40);
  head.write("IDSP", 0, "latin1");
  head.writeInt32LE(2, 4); head.writeInt32LE(2, 8); head.writeInt32LE(0, 12); head.writeFloatLE(Math.hypot(W, H) / 2, 16);
  head.writeInt32LE(W, 20); head.writeInt32LE(H, 24); head.writeInt32LE(1, 28); head.writeFloatLE(0, 32); head.writeInt32LE(0, 36);
  const pc = Buffer.alloc(2); pc.writeInt16LE(256, 0);
  const fr = Buffer.alloc(20);
  fr.writeInt32LE(0, 0); fr.writeInt32LE(-(W >> 1), 4); fr.writeInt32LE(H >> 1, 8); fr.writeInt32LE(W, 12); fr.writeInt32LE(H, 16);
  return Buffer.concat([head, pc, Buffer.from(pal.subarray(0, 768)), fr, Buffer.from(idx)]);
}
/** A sprite's first frame back as RGB: { w, h, rgb }. */
export function decodeSprite(buf) {
  if (buf.toString("latin1", 0, 4) !== "IDSP" || buf.readInt32LE(4) !== 2) throw new Error("not an IDSP v2 sprite");
  const n = buf.readInt16LE(40), pal = buf.subarray(42, 42 + n * 3), f = 42 + n * 3;
  const w = buf.readInt32LE(f + 12), h = buf.readInt32LE(f + 16), idx = buf.subarray(f + 20, f + 20 + w * h), rgb = new Uint8Array(w * h * 3);
  for (let p = 0; p < w * h; p++) { rgb[p * 3] = pal[idx[p] * 3]; rgb[p * 3 + 1] = pal[idx[p] * 3 + 1]; rgb[p * 3 + 2] = pal[idx[p] * 3 + 2]; }
  return { w, h, rgb };
}
const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
const crc32 = (b) => { let c = 0xffffffff; for (let i = 0; i < b.length; i++) c = CRC[(c ^ b[i]) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
/** An RGB picture as a PNG (Paeth-filtered rows). */
export function encodePng(W, H, rgb) {
  const row = W * 3, raw = Buffer.alloc((row + 1) * H);
  for (let y = 0; y < H; y++) {
    raw[y * (row + 1)] = 4;
    for (let x = 0; x < row; x++) {
      const a = x >= 3 ? rgb[y * row + x - 3] : 0, b = y ? rgb[(y - 1) * row + x] : 0, c = x >= 3 && y ? rgb[(y - 1) * row + x - 3] : 0;
      const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
      raw[y * (row + 1) + 1 + x] = (rgb[y * row + x] - (pa <= pb && pa <= pc ? a : pb <= pc ? b : c)) & 255;
    }
  }
  const chunk = (type, data) => { const l = Buffer.alloc(4), t = Buffer.from(type, "latin1"), c = Buffer.alloc(4); l.writeUInt32BE(data.length); c.writeUInt32BE(crc32(Buffer.concat([t, data]))); return Buffer.concat([l, t, data, c]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(W, 0); ihdr.writeUInt32BE(H, 4); ihdr[8] = 8; ihdr[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0))]);
}
/** The .txt beside the sprite (client.dll reads "edge" and, when there, "centre"; "//" lines are comments). */
export function overviewText(name, from, { cx, cy, edge }) {
  let t = `// ${name}'s overview for the Strategy radar and map (tools/radar/h9radar.mjs, from ${from})\nedge ${Math.round(edge)}\n`;
  if (Math.round(cx) || Math.round(cy)) t += `centre ${Math.round(cx)} ${Math.round(cy)}\n`;
  return t;
}
/** "edge" and "centre" back from such a text (the client's reading, h9_strategy_calc.h OverviewEdge / OverviewCentre). */
export function readOverviewText(text) {
  const out = { edge: 0, cx: 0, cy: 0 };
  for (const raw of text.split(/\r?\n/)) {
    const t = raw.trim().split(/\s+/);
    if (t[0] === "edge") out.edge = Number(t[1]) || 0;
    if (t[0] === "centre" || t[0] === "center") { out.cx = Number(t[1]) || 0; out.cy = Number(t[2]) || 0; }
  }
  return out;
}

// ---- the program -----------------------------------------------------------------------------------------------------------------------
const HELP = `HAVOC 9 radar maker: a map's overview for the Strategy radar, minimap and MAP tab.

  node h9radar.mjs <map.bsp | map.map> [more maps] [options]        or drop maps on radar.bat

Writes <map>.spr and <map>.txt (what the game loads from gfx\\overviews) and <map>_overview.png (a full-colour preview).

  --out <folder>        write there instead of beside the map
  --install             also copy the .spr and .txt into <game>\\gfx\\overviews
  --game <folder>       the mod folder for --install (default: the map's own when it is in <mod>\\maps, else this
                        repository's H9XASH\\ts); its WADs are searched too
  --size <pixels>       256, 512, 1024 (default) or 2048
  --style <name>        terrain (default: textures, baked light, relief, shadows) or tactical (flat colours,
                        strong outlines and height bands: easy to read at a glance)
  --edge <units>        half the square's side (default: the map's extent and a margin)
  --centre <x>,<y>      the square's middle (default: the map's middle); "origin" puts it at 0,0, which a client
                        older than the centre line needs
  --margin <units>      room round the map (default: enough for the faded border)
  --zmax <z>, --zmin <z>  leave out surfaces above / below a height (see under roofs, one floor at a time)
  --all-parts           keep small far-off parts (spectator boxes, test rooms) inside the square
  --no-light            ignore the map's baked light
  --no-shadows          no sun shadows
  --wad <file|folder>   more WADs to take textures from (may be given more than once)
  --name <name>         the files' name (default: the map's file name)

Examples:
  node h9radar.mjs C:\\game\\ts\\maps\\ts_metro.bsp
  node h9radar.mjs h9_st_rustwater.bsp --install
  node h9radar.mjs mymap.map --style tactical --size 2048 --out C:\\temp\\radar`;

export function parseArgs(argv) {
  const o = { inputs: [], size: 1024, style: "terrain", wads: [], install: false, light: true, shadows: true, allParts: false };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i], val = () => { if (i + 1 >= argv.length) throw new Error(`${a} wants a value`); return argv[++i]; };
    const num = (v, what) => { const n = Number(v); if (!Number.isFinite(n)) throw new Error(`${what}: not a number: ${v}`); return n; };
    switch (a) {
      case "-h": case "--help": case "/?": o.help = true; break;
      case "--out": o.out = val(); break;
      case "--install": o.install = true; break;
      case "--game": o.game = val(); break;
      case "--size": o.size = num(val(), a); if (!SIZES.includes(o.size)) throw new Error("--size must be 256, 512, 1024 or 2048"); break;
      case "--style": o.style = val().toLowerCase(); if (!["terrain", "tactical"].includes(o.style)) throw new Error("--style is terrain or tactical"); break;
      case "--edge": o.edge = num(val(), a); if (o.edge < 256 || o.edge > 131072) throw new Error("--edge must be 256 to 131072"); break;
      case "--centre": case "--center": {
        const v = val();
        if (/^origin$/i.test(v)) o.centre = [0, 0];
        else { const m = v.split(/[ ,;]+/).map(Number); if (m.length !== 2 || !m.every(Number.isFinite)) throw new Error("--centre is x,y or origin"); o.centre = m; }
        break;
      }
      case "--margin": o.margin = num(val(), a); break;
      case "--zmax": o.zmax = num(val(), a); break;
      case "--zmin": o.zmin = num(val(), a); break;
      case "--all-parts": o.allParts = true; break;
      case "--no-light": o.light = false; break;
      case "--no-shadows": o.shadows = false; break;
      case "--wad": o.wads.push(val()); break;
      case "--name": o.name = val(); break;
      case "--ss": o.ss = num(val(), a); break;
      default:
        if (a.startsWith("-")) throw new Error(`unknown option ${a} (--help lists them)`);
        o.inputs.push(a);
    }
  }
  return o;
}

/** One map made into its overview: the paths written and what was worked out. */
export function makeOverview(input, o, log = console.log) {
  const t0 = Date.now(), ext = path.extname(input).toLowerCase();
  if (!fs.existsSync(input)) throw new Error(`no such file: ${input}`);
  const name = o.name ?? path.basename(input, path.extname(input));
  if (!/^[\w.\-]+$/.test(name)) throw new Error(`the name "${name}" has characters the game's paths do not take (--name sets another)`);
  log(`${name}: reading ${path.basename(input)}`);
  let src;
  if (ext === ".map") src = mapSurfaces(parseMap(fs.readFileSync(input, "latin1")), log);
  else if (ext === ".bsp") src = bspSurfaces(readBsp(fs.readFileSync(input)), o, log);
  else throw new Error(`${path.basename(input)}: give a .bsp or a .map`);
  const up = src.surfaces.filter((s) => s.n[2] > 0.02 && (o.zmax === undefined || Math.min(...zOf(s)) <= o.zmax) && (o.zmin === undefined || Math.max(...zOf(s)) >= o.zmin));
  // textures: the map's own, then the WADs
  const names = [...new Set(src.surfaces.map((s) => s.tex))];
  const wanted = names.filter((n) => !src.embedded.has(n));
  const fromWads = wanted.length ? findTextures(wanted, src.wads, input, [...o.wads, ...(o.game ? [o.game] : [])], log) : new Map();
  const textures = new Map();
  let byName = 0;
  for (const n of names) { const t = src.embedded.get(n) ?? fromWads.get(n); if (!t) byName++; textures.set(n, prepTexture(n, t)); }
  log(`  textures: ${names.length - byName} of ${names.length} found${byName ? `, ${byName} coloured by name` : ""}`);
  // the square
  let auto = playBounds(up, { keepAll: o.allParts, margin: o.margin ?? null });
  if (!o.allParts) {
    const rb = reachableBox(up, src.hull, src.entities, auto.box);
    if (rb) {
      const [a0, b0, a1, b1] = auto.box, box = [Math.max(a0, rb[0]), Math.max(b0, rb[1]), Math.min(a1, rb[2]), Math.min(b1, rb[3])];
      if (box[2] > box[0] && box[3] > box[1] && Math.max(box[2] - box[0], box[3] - box[1]) < 0.97 * Math.max(a1 - a0, b1 - b0)) {
        log(`  players reach x ${box[0]}..${box[2]}, y ${box[1]}..${box[3]}: the scenery beyond is left out of the square (--all-parts keeps it)`);
        auto = { ...squareOf(box, o.margin ?? null), dropped: auto.dropped };
      }
    }
  }
  const view = { cx: o.centre ? o.centre[0] : auto.cx, cy: o.centre ? o.centre[1] : auto.cy, edge: auto.edge };
  if (o.centre && o.edge === undefined) { // round a given centre: wide enough to hold the map
    const [x0, y0, x1, y1] = auto.box, half = Math.max(Math.abs(x0 - view.cx), Math.abs(x1 - view.cx), Math.abs(y0 - view.cy), Math.abs(y1 - view.cy));
    view.edge = Math.ceil(o.margin !== undefined ? half + o.margin : half / (1 - 1.6 * FADE) + 32);
  }
  if (o.edge !== undefined) view.edge = o.edge;
  view.edge = clamp(view.edge, 256, 131072);
  for (const d of auto.dropped) log(`  left out a far-off part about ${d.size} units across at (${d.x}, ${d.y}) (--all-parts keeps it)`);
  log(`  map extent x ${auto.box[0]}..${auto.box[2]}, y ${auto.box[1]}..${auto.box[3]}; square centre (${view.cx}, ${view.cy}), edge ${view.edge}`);
  // the picture
  const W = o.size, pic = render(src.surfaces, textures, src.light, view, { size: W, ss: o.ss ?? 2, style: o.style, light: o.light, shadows: o.shadows, zmax: o.zmax, zmin: o.zmin });
  const faded = fadeEdges(pic.rgb, W);
  const { pal, idx } = quantize(faded, W, W);
  const outDir = path.resolve(o.out ?? path.dirname(path.resolve(input)));
  fs.mkdirSync(outDir, { recursive: true });
  const files = { spr: path.join(outDir, `${name}.spr`), txt: path.join(outDir, `${name}.txt`), png: path.join(outDir, `${name}_overview.png`) };
  fs.writeFileSync(files.spr, encodeSprite(W, W, pal, idx));
  fs.writeFileSync(files.txt, overviewText(name, path.basename(input), view));
  fs.writeFileSync(files.png, encodePng(W, W, faded));
  log(`  ${W} px, ${pic.stats.unitsPerPixel} units a pixel; heights ${pic.stats.heights[0]}..${pic.stats.heights[1]}, contours every ${pic.stats.contour}` + (pic.stats.gain > 1.01 ? `, brightened x${pic.stats.gain}` : ""));
  log(`  wrote ${files.spr}\n        ${files.txt}\n        ${files.png}`);
  if (view.cx || view.cy) log(`  note: the square is not round the world's origin: the .txt's "centre" line needs a client.dll from December 2026 or later (--centre origin for older ones)`);
  if (o.install) {
    let game = o.game;
    if (!game) {
      const dir = path.dirname(path.resolve(input));
      game = path.basename(dir).toLowerCase() === "maps" ? path.dirname(dir) : path.resolve(HERE, "..", "..", "H9XASH", "ts");
    }
    if (!fs.existsSync(game)) throw new Error(`--install: no game folder ${game} (--game names it)`);
    const dest = path.join(game, "gfx", "overviews");
    fs.mkdirSync(dest, { recursive: true });
    for (const k of ["spr", "txt"]) { const to = path.join(dest, path.basename(files[k])); if (path.resolve(to) !== path.resolve(files[k])) fs.copyFileSync(files[k], to); }
    files.installed = dest;
    log(`  installed into ${dest}`);
  }
  log(`  done in ${((Date.now() - t0) / 1000).toFixed(1)} s`);
  return { files, view, auto, stats: pic.stats };
}
const zOf = (s) => { const z = []; for (let k = 2; k < s.pts.length; k += 3) z.push(s.pts[k]); return z; };

function main(argv) {
  let o;
  try { o = parseArgs(argv); } catch (e) { console.error(`error: ${e.message}`); return 2; }
  if (o.help || !o.inputs.length) { console.log(HELP); return o.help ? 0 : 2; }
  if (o.name && o.inputs.length > 1) { console.error("error: --name is for one map at a time"); return 2; }
  let bad = 0;
  for (const input of o.inputs) {
    try { makeOverview(input, o); } catch (e) { bad++; console.error(`${path.basename(input)}: ${e.message}`); }
  }
  return bad ? 1 : 0;
}

if (process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) process.exitCode = main(process.argv.slice(2));
