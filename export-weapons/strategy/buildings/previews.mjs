// Pictures of the Strategy buildings (HAVOC 9), by SMAK's software renderer (the shape, the paint and the skins as the game draws
// them; a stand-in light). For each building:
//   <name>_skins.png    every skin family, front three-quarter: rows neutral, MSR, Insurrection; columns intact, damaged, heavily
//                       damaged (skin = 3 * team + stage)
//   <name>_scene.png    the building with a TS player (merc.mdl, 72 tall) beside it for scale, and for the Vehicle Factory the tank
//                       rolling out of its door, for the Repair Depot the tank parked on its bay; in each side's colours, two views
//   <name>_views.png    skin 3 (MSR) from the front, the side, the back three-quarter and above
//   node buildings/previews.mjs [--out <folder>] [--only st_factory,st_depot] [--player <a TS player .mdl>]
// Default --out is the scratchpad folder strategy_buildings. The scenes are previews only (not written to the game). It takes the
// repository's heavy-job lock (export-map/heavy.mjs).
import { writeFileSync, mkdirSync, readFileSync, existsSync } from "node:fs";
import { join } from "node:path";
import { propMdl, K, ROOT, OUT as MODELS } from "../build/lib.mjs";
import { BUILDINGS, FORTS } from "./models.mjs";
import { heavyLock } from "../../../export-map/heavy.mjs";

const argv = process.argv.slice(2);
const opt = (name, d) => (argv.includes(name) ? argv[argv.indexOf(name) + 1] : d);
const OUT = opt("--out", "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_buildings");
const ONLY = opt("--only", "").split(",").filter(Boolean);
const PLAYER = readFileSync(opt("--player", join(ROOT, "H9XASH/ts/models/player/merc/merc.mdl")));
mkdirSync(OUT, { recursive: true });
heavyLock("Strategy building previews");

const { render, tile, png, posed, textureOf, buildMdl, sequences } = K;
const BG = [104, 100, 96];
const save = (name, img) => { const p = join(OUT, name); writeFileSync(p, png(img.width, img.height, img.rgba)); console.log(p); return p; }; // prettier-ignore
const TEAMS = ["neutral", "MSR", "Insurrection"], STAGES = ["intact", "damaged", "heavily damaged"];
const IDLE = Math.max(0, sequences(PLAYER).findIndex((s) => /idle/i.test(s.name)));
const vehicle = (name) => (existsSync(join(MODELS, `${name}.mdl`)) ? readFileSync(join(MODELS, `${name}.mdl`)) : null);
const TANK = vehicle("st_tank"), HELI = vehicle("st_heli"), DISH = vehicle("st_radar_dish");

const SUPPLY = readFileSync(join(MODELS, "../../../../vehicles/supply/new/st_supply.mdl"));

/** Models' triangles as they stand, as one model: [[mdl, { seq, skin, move: [x, y], turn (degrees about z), ground }]]. */
function merged(list) {
  const meshes = [];
  list.forEach(([mdl, o = {}], n) => {
    const { tris } = posed(mdl, { seq: o.seq ?? 0, skin: o.skin ?? 0, body: o.body ?? 0 });
    const low = o.lift ? -o.lift : o.ground ? Math.min(...tris.flatMap((t) => t.c.map((c) => c.p[2]))) : 0;
    const [mx, my] = o.move ?? [0, 0], r = ((o.turn ?? 0) * Math.PI) / 180, cs = Math.cos(r), sn = Math.sin(r);
    const byTex = new Map();
    for (const t of tris) {
      if (!byTex.has(t.tex.name)) byTex.set(t.tex.name, { texture: { ...textureOf(mdl, t.tex.name), name: `m${n}_${t.tex.name}` }, tris: [] });
      byTex.get(t.tex.name).tris.push(t.c.map((c) => ({ p: [c.p[0] * cs - c.p[1] * sn + mx, c.p[0] * sn + c.p[1] * cs + my, c.p[2] - low], uv: [c.u / t.tex.width, c.v / t.tex.height] })).reverse());
    }
    meshes.push(...byTex.values());
  });
  return buildMdl({ name: "scene.mdl", bodyparts: [{ name: "all", models: [{ name: "all", meshes }] }], quiet: true });
}

// where the player stands and which vehicle is in the scene, by building (the vehicle's skin follows the building's side)
const STAGING = {
  st_factory: { player: [196, -128], vehicle: { move: [176, 0] }, views: [{ yaw: 38, pitch: 16 }, { yaw: -40, pitch: 22 }] },
  st_helipad: { player: [150, -120], vehicle: { model: "heli", move: [0, 0] }, views: [{ yaw: 38, pitch: 30 }, { yaw: -50, pitch: 40 }] },
  st_radar: { player: [60, -30], dish: true, views: [{ yaw: 38, pitch: 12 }, { yaw: -50, pitch: 20 }] },
  st_supplydepot: { player: [106, -110], body: 3, vehicle: { model: "supply", move: [179, 0], turn: 90 }, views: [{ yaw: 25, pitch: 22 }, { yaw: -40, pitch: 35 }] },
  st_depot: { player: [100, -140], vehicle: { move: [240, 0] }, views: [{ yaw: 40, pitch: 18 }, { yaw: -50, pitch: 26 }] },
};

// the three-skin fortifications (build/fortify.mjs): skin = stage only
const ENTRIES = [...BUILDINGS.map((make) => ({ spec: make() })), ...FORTS().map(({ prop, file }) => ({ prop, file }))];
for (const entry of ENTRIES) {
  const spec = entry.spec ?? { name: entry.file.replace(".mdl", ""), parts: [] };

  if (ONLY.length && !ONLY.includes(spec.name)) continue;
  const prop = entry.prop ?? propMdl(spec);
  const stageOnly = prop.families === 3;
  const mdl = prop.mdl;
  for (const w of prop.warnings) console.log(`  ${spec.name}: ${w}`);
  const Q = { yaw: 35, pitch: 18 };

  // every skin family
  if (prop.families > 1) {
    const shots = [], labels = [];
    for (let team = 0; team < (stageOnly ? 1 : 3); team++)
      for (let stage = 0; stage < 3; stage++) {
        const skin = 3 * team + stage;
        shots.push(render(mdl, { ...Q, skin, width: 520, height: 400, background: BG }));
        labels.push(`skin ${skin}: ${TEAMS[team]} ${STAGES[stage]}`);
      }
    save(`${spec.name}_skins.png`, tile(shots, 3, labels));
  }

  // the scene: a player for scale, the vehicle where it belongs
  const st = STAGING[spec.name] ?? {};
  let maxX = -Infinity, minY = Infinity;
  for (const p of spec.parts) for (const t of p.tris) for (const c of t) { maxX = Math.max(maxX, c.p[0]); minY = Math.min(minY, c.p[1]); } // prettier-ignore
  const stand = st.player ?? (Number.isFinite(maxX) ? [maxX + 24, minY + 24] : [90, -60]);
  const shots = [], labels = [];
  for (const team of prop.families > 1 && !stageOnly ? [0, 1, 2] : [0]) {
    const list = [[mdl, { skin: prop.families > 1 ? 3 * team : 0, body: st.body }], [PLAYER, { seq: IDLE, move: stand, ground: true, turn: 180 }]];
    if (st.vehicle?.model === "supply") list.push([SUPPLY, { skin: team, body: 3, move: st.vehicle.move, lift: 2.5, turn: 90 }]);
    else if (st.vehicle && st.vehicle.model === 'heli' && HELI) list.push([HELI, { skin: team, move: st.vehicle.move, lift: 4, turn: 0 }]);
    else if (st.vehicle && TANK) list.push([TANK, { skin: team, move: st.vehicle.move, ground: true, turn: st.vehicle.turn ?? 0 }]);
    if (st.dish && DISH) list.push([DISH, { skin: prop.families > 1 ? 3 * team : 0, move: [0, 0] , lift: 224 }]);
    const scene = merged(list);
    for (const v of st.views ?? [Q, { yaw: -35, pitch: 20 }]) {
      shots.push(render(scene, { ...v, seq: null, width: 720, height: 520, background: BG }));
      labels.push(`${spec.name} skin ${prop.families > 1 ? 3 * team : 0} (${TEAMS[team]}) with merc.mdl (72 tall)${st.vehicle ? (st.vehicle.model === "heli" ? " and st_heli" : st.vehicle.model === "supply" ? " and st_supply" : " and st_tank") : ""}${st.dish ? " and its dish" : ""}`);
    }
  }
  save(`${spec.name}_scene.png`, tile(shots, 2, labels));

  // the other views, MSR
  const skin = prop.families > 1 && !stageOnly ? 3 : 0;
  const views = [["front", { view: "front" }], ["side", { view: "side" }], ["back three-quarter", { yaw: 215, pitch: 20 }], ["above", { yaw: 30, pitch: 62 }]];
  save(`${spec.name}_views.png`, tile(views.map(([, v]) => render(mdl, { ...v, skin, width: 560, height: 420, background: BG })), 2, views.map(([n]) => `skin ${skin} ${n}`)));
  console.log(`${spec.name}: ${prop.size.map((v) => v.toFixed(0)).join(" x ")}, ${prop.triangles} triangles, ${prop.textureCount ?? "?"} textures, ${prop.mdl.length} bytes`);
}
