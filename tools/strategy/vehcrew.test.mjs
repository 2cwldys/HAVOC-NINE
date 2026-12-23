// The seats and grips h9_vehcrew.cpp poses the crews on (reTS/cl_dll/h9_vehcrew_calc.h, Places) are the vehicles' models' own: the
// artist's crew_points in export-weapons/strategy/vehicles/<vehicle>/source/rig.json. A seat in the open has a row, a hidden one none.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = process.env.H9_ROOT || path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const header = process.env.H9_VEHCREW_H || `${root}/reTS/cl_dll/h9_vehcrew_calc.h`;
const vehicles = `${root}/export-weapons/strategy/vehicles`;
// H9_HATCH_MODELS (reTS/dlls/h9_vehicle_models.h) picks the rows: 1 for the models with hatches (each vehicle's new/ folder, where there is one),
// 0 for the ones before them, whose numbers the rig.json files no longer have: those rows are only read.
// The MG Tower's man (dlls/h9_towerman.cpp) is posed by the same table: buildings/mgtower/new/rig.json.
// So is the Anti-Tank Gun's: buildings/atgun/rig.json, checked where the gun's model is in the tree.
const atgun = `${root}/export-weapons/strategy/buildings/atgun/rig.json`;
const rigOf = (name) => name === "atgun" ? atgun : name === "tower" ? `${root}/export-weapons/strategy/buildings/mgtower/new/rig.json` : ["", "new/"].map((d) => `${vehicles}/${name}/${d}source/rig.json`).filter((f) => fs.existsSync(f)).pop();

const text = fs.readFileSync(header, "utf8").replace(/\r/g, "");
const whole = text.slice(text.indexOf("static const Place p[]"), text.indexOf("n = (int)(sizeof(p)"));
const tableOf = (hatches) => whole.replace(/#if H9_HATCH_MODELS\n([^#]*)(?:#else\n([^#]*))?#endif\n/g, (_, a, b) => (hatches ? a : b ?? ""));
const triple = (s) => s.split(",").map((x) => parseFloat(x));
const rowsOf = (table) => [...table.matchAll(/\{"st_(\w+)", (\d+), "(\w+)", (\w+), \{([^}]*)\}, \{([^}]*)\}, (-?[\d.]+), (\w+), "(\w*)", \{([^}]*)\}, \{([^}]*)\}, \{([^}]*)\}/g)]
  .map((m) => ({ vehicle: m[1], seat: +m[2], bone: m[3], pose: m[4], hip: triple(m[5]), foot: triple(m[6]), face: +m[7], hold: m[8], holdBone: m[9], left: triple(m[10]), right: triple(m[11]), axis: triple(m[12]) }));
const near = (a, b) => a.every((x, i) => Math.abs(x - b[i]) < 0.06);

for (const hatches of [0, 1])
{
const table = tableOf(hatches), rows = rowsOf(table);
test(`every row of the table is read (H9_HATCH_MODELS ${hatches})`, () => assert.equal(rows.length, (table.match(/\{"st_/g) || []).length));

for (const vehicle of hatches ? new Set(rows.map((r) => r.vehicle)) : [])
  test(`${vehicle}: the seats and grips are the model's (H9_HATCH_MODELS ${hatches})`, { skip: vehicle === "atgun" && !fs.existsSync(atgun) && "its model is not in the tree yet" }, () => {
    const file = rigOf(vehicle);
    assert.ok(file, `${vehicle} has a rig.json`);
    const crew = JSON.parse(fs.readFileSync(file, "utf8")).crew_points;
    for (const s of crew.seats)
      s.local ??= { hip: s.hip_local, foot: s.foot_local };
    const mine = rows.filter((r) => r.vehicle === vehicle), used = new Set();
    for (const r of mine) {
      const s = crew.seats.find((x) => x.bone === r.bone && near(r.hip, x.local.hip) && near(r.foot, x.local.foot));
      assert.ok(s, `seat ${r.seat} of ${vehicle} is where the model has one`);
      assert.equal(s.pose.toUpperCase(), r.pose, `${s.name}'s pose`);
      assert.equal(s.face, r.face, `${s.name}'s way`);
      assert.ok(!s.hidden, `${s.name} can be seen from outside`);
      used.add(s.name);
      if (r.hold === "HOLD_GRIPS" || r.hold === "HOLD_STICK")
        for (const at of [r.left, r.right])
          assert.ok(crew.grips.some((g) => g.bone === r.holdBone && near(at, g.local) && near(at === r.left && r.hold === "HOLD_STICK" ? [0.53, 0, 0.85] : r.axis, g.axis)), `${s.name} holds a grip of the model at ${at}`);
      if (r.hold === "HOLD_WHEEL")
        assert.ok(crew.wheels.some((w) => w.bone === r.holdBone && near(r.left, w.local) && near(r.axis, w.normal) && Math.abs(w.radius - r.right[0]) < 0.06), `${s.name} holds the model's wheel`);
    }
    assert.deepEqual(crew.seats.filter((s) => !s.hidden && !used.has(s.name)).map((s) => s.name), [], "no seat in the open is left out");
  });
}
