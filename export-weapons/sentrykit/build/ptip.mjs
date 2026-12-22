// The p_ model's attachments 0 and 1 for one of Strategy's tools: its tip (the torch's nozzle, the kit's lens) and a point 6 units
// ahead of it, on the hand's bone (Bip01 DX Mano), as buildGun laid the tool in the hand. The donor's p_ models have none; the client
// draws the tool's effects from them in the third person (reTS/cl_dll/StudioModelRenderer.cpp: the gun anchor of a player holding
// one). Called by each tool's models.mjs after buildGun, with its facts.
import { readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL, fileURLToPath } from "node:url";

const K = await import(pathToFileURL(fileURLToPath(new URL("../../../SMAK/src/index.mjs", import.meta.url))).href);

export function setTip(name, srcDir, outDir, facts) {
  const { muzzle } = JSON.parse(readFileSync(join(srcDir, "v_gun.json"), "utf8"));
  const file = join(outDir, `p_${name}.mdl`);
  const p = readFileSync(file);
  const info = K.readMdl(p);
  const { pose } = K.posed(p, { seq: 0, frame: 0 });
  const hand = info.bones.indexOf("Bip01 DX Mano");
  const inv = K.inverse34(pose[hand]);
  const toP = (q) => q.map((x, k) => x * facts.p.scale + facts.p.shift[k]);
  const list = [0, 6].map((ahead, i) => ({ name: `tip${i}`, bone: hand, pos: K.apply34(inv, toP([muzzle[0] + ahead, muzzle[1], muzzle[2]])) }));
  writeFileSync(file, K.setAttachments(p, list));
  return list;
}
