// The Strategy buildings (HAVOC 9): the six models st_build loads (barracks, refinery, armory, MG tower, research lab) and the
// demolition charge, into ../ts/models/h9/strategy (the same folder as the props). Run: node buildings/models.mjs
// Each has nine skin families: skin = 3 * team + stage (lib.mjs). See README.txt for sizes and the skin formula.
import { propMdl, writeProp } from "../build/lib.mjs";
import { barracks } from "./barracks.mjs";
import { refinery } from "./refinery.mjs";
import { armory } from "./armory.mjs";
import { tower } from "./tower.mjs";
import { lab } from "./lab.mjs";
import { charge } from "./charge.mjs";
import { factory } from "./factory.mjs";
import { depot } from "./depot.mjs";
import { supplydepot } from "./supplydepot.mjs";
import { radar, radarDish } from "./radar.mjs";
import { helipad } from "./helipad.mjs";
import { rtower } from "./rtower.mjs";
import { fortifications } from "../build/fortify.mjs";

export const BUILDINGS = [barracks, refinery, armory, tower, lab, charge, factory, depot, supplydepot, radar, radarDish, helipad, rtower];
/** The three-skin fortifications (build/fortify.mjs): [{ prop, file }]. */
export const FORTS = fortifications;

if (process.argv[1] && process.argv[1].endsWith("models.mjs")) {
  for (const make of BUILDINGS) {
    const spec = make();
    writeProp(propMdl(spec), `${spec.name}.mdl`);
  }
  for (const { prop, file } of fortifications()) writeProp(prop, file);
}
