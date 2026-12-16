// An airlock for a SMAK-built map: its two doors, the lights by them, its pumps and vents, and its lines for
// configs/arp/maps/<map>/air.ini, which ARP_H9Air reads (docs/ARP_AIR.txt). The walls round it are the map's own:
// leave a doorway in them where each door stands.
//
//   import { airlock, airIni } from "../airlock.mjs";
//   const lock = airlock({ name: "south", axis: "y", outer: -3256, inner: -3064, across: [-80, 80], floor: 0, height: 128,
//                          chamber: [-128, -3248, 0, 128, -3072, 144] });
//   world.push(...lock.brushes); entities.push(...lock.entities);
//   writeFileSync("air.ini", airIni({ map: "my_map", rooms: [[x0, y0, z0, x1, y1, z1], ...], locks: [lock] }));
//
// axis: the way through it, "x" or "y"; outer and inner: where each door's middle stands along it; across: the doorway's
// sides on the other axis; chamber: the room between the doors. Each door is two leaves that part. Both want spawnflags 32 and
// wait -1, which this gives them: named by netname, they open as plain doors when walked into where the plugin is not running.
import { pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const S = await import(pathToFileURL(join(HERE, "../SMAK/make/maps/source.mjs")).href);
const { box, brushEntity, pointEntity } = S;

const DEFAULT_LOOK = {
  door: "door_blast2", frame: "h9p_hazard", vent: "gratefloor", pump: "pv_reacgen", pipe: "misc_pipes04", dark: "rub-cover2",
  signs: null, // { outer: "~as_vacuum", inner: "~as_air" }: a sign by each door, inside the chamber (textures of the map's wad, 4:1)
};

/** A box [x0, y0, z0, x1, y1, z1] as SMAK's brush. */
const B = (b, texture) => box([b[0], b[1], b[2]], [b[3], b[4], b[5]], texture);

/**
 * The parts of one airlock: { name, brushes (detail for the map's func_detail), entities, ini (its [lock] section), box }.
 */
export function airlock(o) {
  const look = { ...DEFAULT_LOOK, ...(o.look ?? {}) };
  const { name, axis, outer, inner, across, floor, height, chamber } = o;
  const t = (texture, scale = 1) => ({ name: texture, scale });
  const leaves = o.thick ?? 12;
  const way = Math.sign(inner - outer); // from the vacuum toward the air
  // a box given along the axis (a0, a1) and across it (c0, c1), from z0 to z1
  const at = (a0, a1, c0, c1, z0, z1) => (axis === "y" ? [c0, Math.min(a0, a1), z0, c1, Math.max(a0, a1), z1] : [Math.min(a0, a1), c0, z0, Math.max(a0, a1), c1, z1]);
  const entities = [], brushes = [];
  const mid = (across[0] + across[1]) / 2;
  // across the axis, which way each leaf slides: "w"/"e" for a door across y, "s"/"n" for one across x
  const slide = axis === "y" ? ["w", "e"] : ["s", "n"];
  const angle = { e: 0, n: 90, w: 180, s: 270 };
  const door = (along, which) => {
    const keys = { netname: `${name}_${which}`, spawnflags: 32, wait: -1, speed: 220, lip: 6, movesnd: 2, stopsnd: 1, dmg: 0 };
    [[across[0], mid], [mid, across[1]]].forEach(([c0, c1], k) => {
      const b = at(along - leaves / 2, along + leaves / 2, c0, c1, floor, floor + height);
      entities.push(brushEntity("func_door", [B(b, { sides: t(look.door, height / 128), top: t(look.frame), bottom: t(look.frame) })], { angles: [0, angle[slide[k]], 0], ...keys }));
    });
    // its lights: a glow on each face, over the doorway
    for (const side of [-1, 1]) {
      const p = axis === "y" ? [mid, along + side * (leaves / 2 + 10), floor + height + 12] : [along + side * (leaves / 2 + 10), mid, floor + height + 12];
      entities.push(pointEntity("env_sprite", p.map(Math.round), { netname: `${name}_${which}_lights`, model: "sprites/glow04.spr", rendermode: 5, renderamt: 220, rendercolor: [40, 255, 90], scale: 0.35, spawnflags: 1, framerate: 10 }));
    }
  };
  door(outer, "outer");
  door(inner, "inner");

  // the pumps on one wall, a vent in the ceiling, a pipe between them
  const [cx0, cy0, cz0, cx1, cy1, cz1] = chamber;
  const a0 = axis === "y" ? cy0 : cx0, a1 = axis === "y" ? cy1 : cx1, side0 = axis === "y" ? cx1 : cy1; // the pumps stand by the far side's wall
  const am = (a0 + a1) / 2, len = Math.min(96, (a1 - a0) / 3);
  brushes.push(B(at(am - len / 2, am + len / 2, side0 - 24, side0, cz0, cz0 + 72), { sides: t(look.pump, 0.5), top: t(look.dark), bottom: t(look.dark) }));
  brushes.push(B(at(am - len / 2 + 8, am + len / 2 - 8, side0 - 10, side0, cz0 + 72, cz1), { sides: t(look.pipe), top: t(look.dark), bottom: t(look.dark) }));
  brushes.push(B(at(am - 48, am + 48, mid - 32, mid + 32, cz1 - 4, cz1), { bottom: t(look.vent, 0.5), sides: t(look.dark), top: t(look.dark) }));
  // the signs: on the near wall, one by each door, each in the half of the chamber by its door: clear of the end walls and of
  // the other sign by 8, so that neither runs into a wall's end and out of its far side (4:1, as their pictures; 112 wide at most)
  if (look.signs) {
    const wall = axis === "y" ? cx0 : cy0;
    const wide = Math.min(112, Math.floor(((a1 - a0) / 2 - 12) / 4) * 4), high = Math.round(wide / 4), z0 = floor + 64 + Math.round((28 - high) / 2);
    for (const [which, end] of [["outer", outer], ["inner", inner]]) {
      const texture = look.signs[which];
      if (!texture || wide < 32) continue;
      const near = Math.abs(end - a0) < Math.abs(end - a1) ? a0 : a1, along = near + (near === a0 ? 1 : -1) * (8 + wide / 2);
      const lo = at(along - wide / 2, along + wide / 2, wall, wall + 4, z0, z0 + high);
      const face = S.fitted(texture, [256, 64], [lo[0], lo[1], lo[2]], [lo[3], lo[4], lo[5]], { whole: true });
      const looks = axis === "y" ? (n) => n[0] > 0.9 : (n) => n[1] > 0.9;
      brushes.push(box([lo[0], lo[1], lo[2]], [lo[3], lo[4], lo[5]], (n) => (looks(n) ? S.textureFor(face, n) : t(look.dark))));
    }
  }

  // its box for the air: from the outer door's middle to a little past the inner door, where the air is
  const lockBox = at(outer, inner + way * (leaves / 2 + 16), axis === "y" ? cx0 : cy0, axis === "y" ? cx1 : cy1, cz0, cz1);
  const ini = [`[lock ${name}]`, `box = ${lockBox.join(" ")}`, `outer = ${name}_outer`, `inner = ${name}_inner`, `outer_lights = ${name}_outer_lights`, `inner_lights = ${name}_inner_lights`, ...(o.cycle ? [`cycle = ${o.cycle}`] : [])].join("\n");
  return { name, brushes, entities, ini, box: lockBox };
}

/** air.ini: the rooms that always have air, then the locks. */
export function airIni({ map, rooms = [], locks = [], made = "" }) {
  return [
    `; air.ini of ${map}: the rooms with air and the airlocks, for ARP_H9Air (docs/ARP_AIR.txt).${made ? ` Written by ${made}: change that, not this.` : ""}`,
    "",
    ...rooms.map((b, i) => `${i % 8 ? "" : "[room]\n"}box = ${b.map(Math.round).join(" ")}`),
    "",
    ...locks.map((l) => `${l.ini}\n`),
  ].join("\n");
}
