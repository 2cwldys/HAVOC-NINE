// The Strategy mode's props, all of them (HAVOC 9): the four barricades, the resource node and the capture beacon.
//   node export-weapons/strategy/build/models.mjs
// Writes ../ts/models/h9/strategy/*.mdl. Previews: node build/previews.mjs (see its header). The README.txt lists each model.
import { writeProp } from "./lib.mjs";
import { barricades } from "./barricades.mjs";
import { nodeProp } from "./node.mjs";
import { beaconProp } from "./beacon.mjs";

for (const { prop, file } of [...barricades(), nodeProp(), beaconProp()]) writeProp(prop, file);
