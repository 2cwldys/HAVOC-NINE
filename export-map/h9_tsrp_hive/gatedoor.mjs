// addGateDoor(map): a blast door that never opens on the wall behind the adventure gate (ARP_H9Gate, configs\arp\maps\h9_tsrp_hive\gates.ini, gate at
// 92.96 167.56 -2243.97). The gate stands at the west end of a sewer tunnel in Alexandria; the end wall is x 48, from y 120 to 232, floor -2280, ceiling -2176.
// The door wears the starport's picture (CYBERDOOR, fitted whole over both leaves, as on port_door) in a frame of the tunnel's own wall (dwall2b,
// lined up with the wall round it).
// World brushes: solid as the wall, nothing opens or names them. They stand 8 to 12 units out from the wall; the gate's place is 45 units out.
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { M, SMAK } from "../lib.mjs";
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const { box, fitted } = S;

// the end wall of the tunnel, and how far the door stands out of it
export const GATE_WALL = { x: 48, y0: 120, y1: 232, floor: -2280, top: -2176 };
const FRAME = { post: 14, lintel: 12, out: 12 }, LEAF_OUT = 8;
const HAZARD = { name: "h9p_hazard", scale: 1 }, DARK = { name: "d_drkmtl_mpanel", scale: 1 };
// the tunnel's walls: dwall2b, its rows at the same heights as on every wall there (shift -2568 down the wall)
const WALL = (() => { const side = { name: "dwall2b", scale: 1, offset: [0, -2568] }, flat = { name: "dwall2b", scale: 1, offset: [0, 0] }; return { top: flat, bottom: flat, east: side, west: side, north: side, south: side }; })();

export function gateDoor() {
  const W = GATE_WALL, x1 = W.x + FRAME.out;
  const y0 = W.y0 + FRAME.post, y1 = W.y1 - FRAME.post, lintel = W.top - FRAME.lintel, m = (y0 + y1) / 2;
  const brushes = [];
  // the frame: two posts against the tunnel's walls and a lintel under its ceiling
  for (const [a, b] of [[W.y0, y0], [y1, W.y1]]) brushes.push(box([W.x, a, W.floor], [x1, b, W.top], WALL));
  brushes.push(box([W.x, y0, lintel], [x1, y1, W.top], WALL));
  // the two leaves, one picture over both
  const whole = { min: [W.x, y0, W.floor], max: [W.x + LEAF_OUT, y1, lintel] };
  const pic = fitted("CYBERDOOR", [128, 128], whole.min, whole.max, { whole: true });
  for (const [a, b] of [[y0, m], [m, y1]]) brushes.push(box([W.x, a, W.floor], [W.x + LEAF_OUT, b, lintel], { ...pic, top: DARK, bottom: DARK, north: HAZARD, south: HAZARD }));
  return brushes;
}

const boxOf = (b) => {
  const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
  for (const f of M.shapeOf(b).faces) for (const p of f.polygon ?? []) for (let a = 0; a < 3; a++) { min[a] = Math.min(min[a], p[a]); max[a] = Math.max(max[a], p[a]); }
  return { min, max };
};

export function addGateDoor(map) {
  const W = GATE_WALL;
  // the wall must be where it was measured: a world face at x 48 that looks east over the whole end of the tunnel
  const wall = map.brushes.some((b) => M.shapeOf(b).faces.some((f) => {
    const q = f.polygon ?? [];
    return q.length > 2 && q.every((p) => Math.abs(p[0] - W.x) < 0.01) && Math.min(...q.map((p) => p[1])) <= W.y0 && Math.max(...q.map((p) => p[1])) >= W.y1 && Math.min(...q.map((p) => p[2])) <= W.floor && Math.max(...q.map((p) => p[2])) >= W.top;
  }));
  if (!wall) throw new Error("the gate's door: the end wall of the tunnel at x 48 is not where it was");
  // nothing else may stand where the door goes
  const lo = [W.x + 0.5, W.y0 + 0.5, W.floor + 0.5], hi = [W.x + FRAME.out - 0.5, W.y1 - 0.5, W.top - 0.5];
  const meets = (b) => { const q = boxOf(b); return [0, 1, 2].every((a) => q.min[a] < hi[a] && q.max[a] > lo[a]); };
  const inWay = [...map.brushes.filter(meets), ...map.entities.flatMap((e) => (e.brushes ?? []).filter(meets))];
  if (inWay.length) throw new Error(`the gate's door: ${inWay.length} brushes stand where it goes, the first at ${JSON.stringify(boxOf(inWay[0]))}`);
  const brushes = gateDoor();
  map.brushes.push(...brushes);
  return { brushes: brushes.length };
}
