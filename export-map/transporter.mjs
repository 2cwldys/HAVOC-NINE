// A transporter for a SMAK-built map: a pad, a console beside it, the posts and the light round it, and its lines for
// configs/arp/maps/<map>/transporters.ini, which ARP_H9Transporter reads (docs/ARP_TRANSPORTERS.txt). Press E on the console:
// whoever pressed it and everybody on the pad go to the other end, on the same map, in ARP_H9Beam's light.
//
//   import { transporter, transportersIni } from "../transporter.mjs";
//   const pad = transporter({ name: "mine", at: [450, 5100, -4064], to: [[-700, -2624, 0, 180], ...], title: "Cinder Station" });
//   world.push(...pad.brushes); entities.push(...pad.entities);
//   writeFileSync("transporters.ini", transportersIni({ map: "my_map", transporters: [pad] }));
//
// at: the middle of the pad on the floor; face: the way the console looks at it from ("n", "s", "e", "w": the console stands on that
// side of the pad); to: the places where they arrive, [x, y, floor z, yaw], one for each who goes at once (8 at most). The places to
// arrive are the map's own: nothing is built there.
import { pathToFileURL } from "node:url";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const S = await import(pathToFileURL(join(HERE, "../SMAK/make/maps/source.mjs")).href);
const { box, brushEntity, pointEntity, cylinder, light } = S;

const DEFAULT_LOOK = {
  pad: "flr_diamond", rim: "h9p_hazard", base: "rub-cover2", post: "metal_rusty5eee", screen: "comp_screens03", glass: "~as_voidstone",
  color: [180, 90, 255],
};

/** A box [x0, y0, z0, x1, y1, z1] as SMAK's brush. */
const B = (b, texture) => box([b[0], b[1], b[2]], [b[3], b[4], b[5]], texture);

/**
 * The parts of one transporter: { name, brushes (detail for the map's func_detail), entities, ini (its section), pad (the box riders stand in) }.
 */
export function transporter(o) {
  const look = { ...DEFAULT_LOOK, ...(o.look ?? {}) };
  const { name, at, to } = o;
  const [x, y, z] = at, r = o.radius ?? 80, face = o.face ?? "s";
  const t = (texture, scale = 1) => ({ name: texture, scale });
  const brushes = [], entities = [];
  if (!to?.length) throw new Error(`transporter ${name}: no place to arrive`);
  if (to.length > 8) throw new Error(`transporter ${name}: more than 8 places to arrive`);

  // the pad: a low disc on a darker base, its rim striped
  brushes.push(cylinder("z", [x, y], r + 16, z - 8, z + 4, { top: t(look.base), sides: t(look.rim), bottom: t(look.base) }, { sides: 16, snap: 1 }));
  brushes.push(cylinder("z", [x, y], r, z + 4, z + 8, { top: t(look.pad), sides: t(look.rim), bottom: t(look.base) }, { sides: 16, snap: 1 }));
  // the light in it: a glowing disc that bodies pass through
  entities.push(brushEntity("func_illusionary", [cylinder("z", [x, y], r - 12, z + 8, z + 9, t(look.glass, 0.5), { sides: 16, snap: 1 })], { rendermode: 5, renderamt: 120 }));
  // three posts round it with an emitter on each, and the light over it
  for (let k = 0; k < 3; k++) {
    const a = (k * 2 * Math.PI) / 3 + Math.PI / 2, px = Math.round(x + Math.cos(a) * (r + 30)), py = Math.round(y + Math.sin(a) * (r + 30));
    brushes.push(B([px - 8, py - 8, z - 8, px + 8, py + 8, z + 176], { sides: t(look.post), top: t(look.base), bottom: t(look.base) }));
    brushes.push(B([px - 12, py - 12, z + 176, px + 12, py + 12, z + 192], { sides: t(look.rim), top: t(look.base), bottom: t(look.base) }));
    entities.push(pointEntity("env_sprite", [px, py, z + 200], { model: "sprites/glow04.spr", rendermode: 5, renderamt: 220, rendercolor: look.color, scale: 0.3, spawnflags: 1, framerate: 10 }));
  }
  entities.push(light([x, y, z + 150], { color: look.color, brightness: o.brightness ?? 280 }));
  entities.push(pointEntity("env_sprite", [x, y, z + 24], { model: "sprites/glow04.spr", rendermode: 5, renderamt: 150, rendercolor: look.color, scale: 0.8, spawnflags: 1, framerate: 10 }));

  // the console: a stand on the side given, its screen toward the pad; E on it starts the transporter
  const dir = { n: [0, 1], s: [0, -1], e: [1, 0], w: [-1, 0] }[face], d = r + 64, cx = x + dir[0] * d, cy = y + dir[1] * d;
  const wide = dir[0] ? [cx - 12, cy - 24, cx + 12, cy + 24] : [cx - 24, cy - 12, cx + 24, cy + 12];
  brushes.push(B([wide[0], wide[1], z - 8, wide[2], wide[3], z + 40], { sides: t(look.post), top: t(look.base), bottom: t(look.base) }));
  // the screen looks back at the pad: the side facing -dir
  const screenSide = { n: "south", s: "north", e: "west", w: "east" }[face];
  entities.push(brushEntity("func_button", [B([wide[0] - 2, wide[1] - 2, z + 40, wide[2] + 2, wide[3] + 2, z + 72], { sides: t(look.base), top: t(look.base), bottom: t(look.base), [screenSide]: t(look.screen, 0.25) })],
    { netname: `${name}_console`, spawnflags: 1, wait: 1, sounds: 0 }));
  entities.push(light([Math.round(cx - dir[0] * 20), Math.round(cy - dir[1] * 20), z + 80], { color: [150, 200, 255], brightness: 120 }));

  // the box riders stand in: over the pad, the height of a body
  const pad = [x - r, y - r, z, x + r, y + r, z + 96].map(Math.round);
  const ini = [
    `[transporter ${name}]`, `console = ${name}_console`, `pad = ${pad.join(" ")}`,
    ...to.map((p) => `to = ${p.slice(0, 3).map(Math.round).join(" ")} ${Math.round(p[3] ?? 0)}`),
    ...(o.hold ? [`hold = ${o.hold}`] : []), ...(o.title ? [`title = ${o.title}`] : []),
  ].join("\n");
  return { name, brushes, entities, ini, pad };
}

/** transporters.ini: every transporter of the map. */
export function transportersIni({ map, transporters = [], made = "" }) {
  return [
    `; transporters.ini of ${map}: the transporter pads, for ARP_H9Transporter (docs/ARP_TRANSPORTERS.txt).${made ? ` Written by ${made}: change that, not this.` : ""}`,
    "",
    ...transporters.map((p) => `${p.ini}\n`),
  ].join("\n");
}
