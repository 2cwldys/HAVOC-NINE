// Preview pictures of a model: what the player sees (first person), in a hand (third person: the p_ model on TS's
// player model), and lying on the ground. SMAK's pictures use a plain light of their own: shape, size and
// texture are true, brightness is not.
import { readFileSync } from "node:fs";
import { smak, writePng, TS_MODELS } from "./common.mjs";

/** First person: the idle pose as the player sees it, and the middle of the first swing, side by side. */
export function previewView(mdl, path, seqs = [["idle", 10], ["slash1", 14]]) {
  const info = smak.sequences(mdl);
  const tiles = seqs.map(([name, frame]) => {
    const seq = info.findIndex((s) => s.name === name);
    return smak.render(mdl, { view: "first", body: 0, seq: seq < 0 ? 0 : seq, frame, width: 560, height: 420 });
  });
  const t = smak.tile(tiles, tiles.length, seqs.map(([n, f]) => `${n} ${f}`));
  writePng(path, t);
}

/** Third person: the p_ model on TS's player model, which holds it as TS holds the stand-in; four sides, zoomed on the hand. */
export function previewHand(pmdl, path, idle = "katana_idle") {
  const player = readFileSync(TS_MODELS + "/player.mdl");
  const all = smak.sequences(player);
  const seq = Math.max(0, all.findIndex((s) => s.name === idle));
  const both = smak.together([{ mdl: player, body: 0 }, { mdl: pmdl, body: 0 }]);
  const tiles = [0, 90, 180, 270].map((yaw) => smak.render(both, { view: "orbit", seq, frame: 0, yaw, pitch: 8, width: 360, height: 480, zoom: 1.1 }));
  const wide = smak.tile(tiles, 4, ["front", "right", "back", "left"]);
  writePng(path, wide);
}

/** The ground model: from three sides and from above, as it lies. */
export function previewGround(mdl, path) {
  const tiles = [[30, 25], [120, 25], [210, 25], [0, 85]].map(([yaw, pitch]) => smak.render(mdl, { view: "orbit", seq: 0, frame: 0, yaw, pitch, width: 360, height: 300, zoom: 1.0 }));
  writePng(path, smak.tile(tiles, 4, ["", "", "", "above"]));
}
