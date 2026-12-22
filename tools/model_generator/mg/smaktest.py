"""The written .mdl tested by SMAK, and the table of what can be done about each fault.

    test(mdl, skeleton, ...)     SMAK's own reading of the file (mg/smak_test.mjs): [{"test", "ok", "value", "limit", "said"}], and a picture of
                                 the fixed poses (stand, stand from behind, walk, run, aim up, aim down, crouch)
    fix(mdl, skeleton, action)   one thing mended by SMAK in the file, nothing else in it touched
    ACTIONS                      every repair by name: who does it, on what, with which strength. The repair loop (mg/heal.py), the MCP server
                                 and the optional helper (mg/agent.py) all choose from this one table; there is no other way to change a model
A result with any row not ok is a model that is not finished. ASCII only.
"""
from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

from mg import paths
from mg import smak as SM

SCRIPT = Path(__file__).resolve().parent / "smak_test.mjs"
TORN = 3.5             # of the surface, the share torn long in the worst fixed pose, in percent: 22 of 26 hand-made game models stay under
SPIKES = 6             # points that stand far out of the surface: 22 of the same 26 have no more
SHAPE = ("bones", "holes", "torn", "spikes", "triangles", "points")          # tests whose faults are the shape's or its bones'
# name: who does it, whether it takes an area, its strength (least, usual, most) or None, the tests or faults it is for, and what it does
ACTIONS = {
    "controllers": ("SMAK", False, None, ("controllers",), "the bone controllers set as the skeleton's: legs and body turn apart when walking sideways"),
    "hitboxes": ("SMAK", False, None, ("hitboxes",), "the hit boxes set as the skeleton's"),
    "attachments": ("SMAK", False, None, ("attachments",), "the attachments set as the skeleton's"),
    "names": ("SMAK", False, None, ("names",), "the name inside the file set"),
    "texture": ("SMAK", False, None, ("texture",), "the picture made for the model put in again"),
    "surface": ("SMAK", False, None, ("winding", "normals"), "every triangle turned to face outward, every normal worked out again"),
    "holes": ("the tool", True, None, ("hole",), "open edges closed"),
    "part": ("the tool", True, None, ("webs",), "the triangles that join an arm to the body taken out, both sides closed"),
    "budget": ("the tool", False, None, ("budget",), "the mesh cut down to its triangle budget"),
    "limb": ("the tool", True, None, ("no bone",), "a limb's points hung on its own bones"),
    "seams": ("the tool", True, None, ("deform", "torn", "turned", "webs"), "which bone each point at a joint follows, chosen again for the least tearing"),
    "one": ("the tool", True, None, ("deform", "torn", "turned"), "the area made stiff: all its points on the bone most of them follow"),
    "ring": ("Blender", True, (0.6, 1.6, 2.4), ("deform", "torn", "turned"), "two clean rings of points cut round a joint; strength: how wide apart"),
    "smooth": ("Blender", True, (1, 4, 20), ("deform", "torn", "turned", "crumpled", "spikes", "webs"), "the area relaxed, its volume kept; strength: rounds"),
    "spikes": ("Blender", True, (1, 3, 10), ("spikes", "deform", "torn", "turned", "crumpled"), "only points standing far out pulled in; strength: rounds"),
}
ON_FILE = tuple(k for k, v in ACTIONS.items() if v[0] == "SMAK")


def table() -> list:
    """ACTIONS as rows, for a reader or a client."""
    return [{"action": k, "by": v[0], "area": v[1], "strength": None if v[2] is None else {"least": v[2][0], "usual": v[2][1], "most": v[2][2]},
             "for": list(v[3]), "does": v[4]} for k, v in ACTIONS.items()]


def allowed(action, area=None, strength=None):
    """(action, area, strength) as the table allows them, or a ValueError: no other name, area or number gets through."""
    from mg import touch as T
    if action not in ACTIONS:
        raise ValueError("no such action: %r; there are: %s" % (str(action)[:40], ", ".join(ACTIONS)))
    _, wants, span, _, _ = ACTIONS[action]
    if wants:
        if area not in T.AREAS:
            raise ValueError("%s needs an area: %s" % (action, ", ".join(T.AREAS)))
        if action == "ring" and str(area).split(" ")[-1] not in ("shoulder", "elbow", "wrist", "hip", "knee", "ankle"):
            raise ValueError("ring is for a shoulder, elbow, wrist, hip, knee or ankle")
    else:
        area = None
    if span is None or strength is None:
        return action, area, None
    if isinstance(strength, bool) or not isinstance(strength, (int, float)) or not span[0] <= strength <= span[2]:
        raise ValueError("%s takes a strength from %g to %g" % (action, span[0], span[2]))
    return action, area, strength


def _run(job: dict, work: str) -> dict:
    miss = SM.available()
    if miss:
        raise RuntimeError(miss)
    os.makedirs(work, exist_ok=True)
    jf = os.path.join(work, "_smak_test_job.json")
    with open(jf, "w", encoding="ascii") as f:
        json.dump(dict(job, smak=str(paths.smak() / "src" / "index.mjs")), f)
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    try:
        p = subprocess.run([paths.node(), str(SCRIPT), jf], capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=flags,
                           timeout=300)
    finally:
        os.remove(jf)
    lines = [x for x in (p.stdout or "").splitlines() if x.startswith("{")]
    if p.returncode != 0 or not lines:
        err = [x for x in (p.stderr or "").splitlines() if "Error" in x] or [x for x in (p.stderr or "").splitlines() if x.strip()][-3:]
        raise RuntimeError("SMAK could not test the model: %s" % (" / ".join(err)[:300] or "exit code %d" % p.returncode))
    return json.loads(lines[-1])


def _limbs(sk) -> list:
    from mg import heal as H
    return [[int(sk.bone(role, side)), "%s %s" % ("left" if side == "L" else "right", word)] for side in "LR" for role, word in H.LIMB_ROLES
            if sk.bone(role, side) is not None]


def _joint(sk, a: int, b: int) -> str | None:
    """The joint between two bones, as an area's name."""
    from mg import touch as T
    side = next((str(sk.side[x]) for x in (a, b) if str(sk.side[x]) in "LR"), None)
    if side is None:
        return None
    roles = {str(sk.role[a]), str(sk.role[b])}
    for joint, (under, over) in T.JOINT.items():
        if under in roles and roles & set(over):
            return "%s %s" % ("left" if side == "L" else "right", joint)
    return "%s %s" % ("left" if side == "L" else "right", "shoulder" if roles & {"upperarm", "forearm", "hand", "finger"} else "hip")


def _area(sk, bone: int) -> str:
    """The area a bone's points are in."""
    from mg import touch as T
    role, side = str(sk.role[bone]), str(sk.side[bone])
    for area, roles in T.LIMB.items():
        if role in roles and side in "LR":
            return "%s %s" % ("left" if side == "L" else "right", area)
    return {"head": "head", "neck": "neck", "pelvis": "pelvis"}.get(role, "chest")


def test(mdl: str, skeleton: str, triangles: int = 2000, pictures: str | None = None, sk=None, work: str | None = None, name: str | None = None) -> dict:
    """{"rows", "ok", "torn at" and "spikes at" (areas, the worst first), "warnings", "picture"} of a written .mdl. sk: the skeleton read already."""
    from mg import rig as RG
    name = name or os.path.splitext(os.path.basename(mdl))[0]
    if sk is None:
        m = RG.load(skeleton)
        seq = RG._candidates(m, "match")[0][2]
        bw = RG.pose_matrices(m, seq)
        sk = RG.SK.Skel(m, bw, *RG.ref_mesh(m, bw))
    folder = os.path.dirname(os.path.abspath(mdl))
    bmp = os.path.join(folder, name + ".bmp")
    r = _run({"mdl": os.path.abspath(mdl), "skeleton": os.path.abspath(skeleton), "name": name, "triangles": int(triangles), "limbs": _limbs(sk),
              "texture": bmp if os.path.isfile(bmp) else None, "torn": TORN, "spikes": SPIKES, "pictures": os.path.abspath(pictures) if pictures else None, "fix": None},
             work or folder)
    at = {}
    for t in r["torn"]:
        j = _joint(sk, t["a"], t["b"])
        if j:
            at[j] = at.get(j, 0) + t["edges"]
    for row in r["rows"]:
        row["mended by"] = next(("%s (%s)" % (k, v[0]) for k, v in ACTIONS.items() if row["test"] in v[3]), None)
    pic = r["pictures"][0] if r["pictures"] else None
    return {"rows": r["rows"], "ok": all(x["ok"] for x in r["rows"]), "torn at": sorted(at, key=lambda k: -at[k]),
            "spikes at": [_area(sk, x["bone"]) for x in r["spiked"]], "warnings": r["warnings"][:6],
            "picture": pic and pic["file"], "poses": pic and pic["poses"]}


def fix(mdl: str, skeleton: str, action: str, name: str | None = None, work: str | None = None) -> str:
    """One of SMAK's own mends on the written file, in place; what was done. The caller keeps the file as it was."""
    if action not in ON_FILE:
        raise ValueError("%s is not one of SMAK's: %s" % (action, ", ".join(ON_FILE)))
    name = name or os.path.splitext(os.path.basename(mdl))[0]
    bmp = os.path.join(os.path.dirname(os.path.abspath(mdl)), name + ".bmp")
    new = os.path.abspath(mdl) + ".new"
    try:
        r = _run({"mdl": os.path.abspath(mdl), "skeleton": os.path.abspath(skeleton), "name": name, "triangles": 0, "limbs": [], "torn": TORN, "spikes": SPIKES,
                  "texture": bmp if os.path.isfile(bmp) else None, "pictures": None, "fix": action, "out": new}, work or os.path.dirname(os.path.abspath(mdl)))
        os.replace(new, mdl)
    finally:
        if os.path.exists(new):
            os.remove(new)
    return r["said"]


def words(t: dict) -> list:
    """The test in plain lines."""
    bad = [r for r in t["rows"] if not r["ok"]]
    out = ["SMAK's test: %s" % ("every one of %d tests passed" % len(t["rows"]) if not bad else "%d of %d tests FAILED" % (len(bad), len(t["rows"])))]
    return out + ["  %-11s %s  %s" % (r["test"], "ok  " if r["ok"] else "FAIL", r["said"]) for r in t["rows"]]
