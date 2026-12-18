// The Strategy mode's set pieces (HAVOC 9, the Rustwater map's props): the pipes, the lattice girders, the concrete slabs, the tipped
// ore car, and the cooling tower's shell and the stack's crown. Writes ../ts/models/h9/strategy/*.mdl (nine models, two skins each).
//   node export-weapons/strategy/setpieces/models.mjs
// Previews: node export-weapons/strategy/setpieces/previews.mjs. The README.txt lists each model, its size and its skins.
import { writeProp } from "./lib.mjs";
import { pipes } from "./pipes.mjs";
import { girders } from "./girders.mjs";
import { slabs } from "./slabs.mjs";
import { orecar } from "./orecar.mjs";
import { towers } from "./towers.mjs";

for (const { prop, file } of [...pipes(), ...girders(), ...slabs(), ...orecar(), ...towers()]) writeProp(prop, file);
