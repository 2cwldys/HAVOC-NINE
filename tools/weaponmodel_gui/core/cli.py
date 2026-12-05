"""The command line: h9wm make | info | check | families | selftest | licenses | version.  CLI.txt is the manual. ASCII only."""
from __future__ import annotations

import argparse
import json
import os
import sys

import numpy as np

from . import export, job as J, verify
from .donor import Donor, bundled_families
from .weapon import Placement, Weapon

VERSION = "0.1.0"
KEYS = {"flip_barrel": lambda v: v.lower() in ("1", "true", "yes", "on"), "flip_up": lambda v: v.lower() in ("1", "true", "yes", "on"),
        "roll": int, "scale": float, "rot": lambda v: tuple(float(x) for x in v.split(",")), "off": lambda v: tuple(float(x) for x in v.split(",")),
        "muzzle": lambda v: tuple(float(x) for x in v.split(","))}


def _per_variant(items, cast, what):
    out = {}
    for it in items or []:
        if "=" not in it:
            raise SystemExit("%s: expected v=NUMBER,p=NUMBER,w=NUMBER, got %r" % (what, it))
        for part in it.split(","):
            if "=" in part:
                k, v = part.split("=", 1)
                out[k.strip()] = cast(v)
    return out


def _placements(args, variants):
    pls = {k: Placement() for k in variants}
    if args.project:
        data = json.load(open(args.project))
        for k, d in data.get("placements", {}).items():
            if k in pls:
                pls[k] = export.placement_from(d)
    top = {}
    if args.flip_barrel:
        top["flip_barrel"] = True
    if args.flip_up:
        top["flip_up"] = True
    if args.roll:
        top["roll"] = args.roll
    if args.rot:
        top["rot"] = tuple(float(x) for x in args.rot.split(","))
    if args.off:
        top["off"] = tuple(float(x) for x in args.off.split(","))
    if args.scale != 1.0:
        top["scale"] = args.scale
    for k in variants:
        for a, v in top.items():
            setattr(pls[k], a, v)
    for spec in args.place or []:
        # v:off=1,0,0   or   all:scale=1.1
        who, rest = spec.split(":", 1)
        key, val = rest.split("=", 1)
        if key not in KEYS:
            raise SystemExit("--place: unknown setting %r (use %s)" % (key, ", ".join(KEYS)))
        for k in (variants if who == "all" else who):
            if k in pls:
                setattr(pls[k], key, KEYS[key](val))
    return pls


def cmd_make(a):
    variants = "".join(c for c in a.variants if c in "vpw")
    donors = {}
    if a.family:
        donors = J.donors_for(a.family, a.donor_dir)
    for k in "vpw":
        p = getattr(a, "donor_" + k)
        if p:
            donors[k] = p
    donors = {k: v for k, v in donors.items() if k in variants}
    if not donors:
        raise SystemExit("give a donor: --family NAME (see: h9wm families) or --donor-v/--donor-p/--donor-w PATH")
    name = a.name or os.path.splitext(os.path.basename(a.weapon))[0]
    name = "".join(ch for ch in name.lower() if ch.isalnum() or ch in "_-")[:24] or "weapon"
    job = J.Job(a.weapon, name, a.texture, donors, _placements(a, variants), variants, _per_variant(a.tris, int, "--tris"),
                _per_variant(a.texsize, int, "--texsize"), a.dither, a.brightness, family=a.family or "")
    for spec in a.assign or []:
        # v:3=36  island 3 of the v_ build on bone 36
        who, rest = spec.split(":", 1)
        isl, bone = rest.split("=", 1)
        job.assign.setdefault(who, {})[int(isl)] = int(bone)
    for spec in a.event or []:
        # v:3.0=sound/x.wav  sequence 3, event 0
        who, rest = spec.split(":", 1)
        key, text = rest.split("=", 1)
        s, e = key.split(".")
        job.events.setdefault(who, {})[(int(s), int(e))] = text
    if a.project:
        po = json.load(open(a.project)).get("options", {})
        job.hands = po.get("hands") or None
        job.player = po.get("player")
        if po.get("player_pose"):
            job.player_pose = tuple(po["player_pose"])
    def hand_vec(text, spec):
        v = [float(x) for x in text.split(",") if x != ""]
        if not v or len(v) > 6:
            raise SystemExit("hand offsets are rx,ry,rz[,x,y,z] (degrees, then units), got %r" % spec)
        v = (v + [0.0] * 6)[:6]
        return [v[3], v[4], v[5], v[0], v[1], v[2]]

    for spec in a.hand or []:
        # Bone16:20,0,0  turn 20 degrees about x;  Bone16:0,0,0,1,0,0  move 1 unit along x  (every animation)
        bone, _, vals = spec.partition(":")
        job.hands = dict(job.hands or {})
        job.hands.setdefault("all", {})[bone] = hand_vec(vals, spec)
    for spec in a.hand_anim or []:
        # reload:Bone16:20,0,0  one animation, by name or #number
        anim, bone, vals = spec.split(":", 2)
        job.hands = dict(job.hands or {})
        job.hands.setdefault("animations", {}).setdefault(anim, {})[bone] = hand_vec(vals, spec)
    for spec in a.hand_key or []:
        # reload@12:Bone16:20,0,0  a keyframe: the offset is blended between keys
        head, bone, vals = spec.split(":", 2)
        anim, _, frame = head.partition("@")
        job.hands = dict(job.hands or {})
        job.hands.setdefault("keys", {}).setdefault(anim, {}).setdefault(str(int(frame)), {})[bone] = hand_vec(vals, spec)
    if a.player:
        job.player = a.player
    if a.player_pose:
        sq, _, fr = a.player_pose.partition(":")
        job.player_pose = (int(sq), float(fr or 0))
    results, checks, w = J.run(job, log=print)
    if not results:
        return 2
    paths = export.save_all(results, a.out, name, a.weapon, job.family, donors, job.placements, w.src.name,
                            options={"tris": job.targets, "texsize": job.texsizes, "player": job.player,
                                     "player_pose": list(job.player_pose) if job.player_pose else None,
                                     "hands": job.hands or None}, log=print)
    if a.install:
        export.install(paths, a.install, a.subfolder, log=print)
    bad = [k for k, c in checks.items() if verify.verdict(c) == "FAIL"]
    print("result:", "FAIL in " + ",".join(bad) if bad else "all checks passed")
    return 1 if bad else 0


def cmd_info(a):
    ext = os.path.splitext(a.file)[1].lower()
    if ext == ".mdl":
        d = Donor(a.file)
        s = d.donor_weapon_stats()
        print("%s: kind %s_, %d bones, %d sequences, %d textures" % (os.path.basename(a.file), d.kind, len(d.bones), len(d.sequences), len(d.parts.textures)))
        print("  weapon bone %d (%s); weapon bones: %s" % (d.weapon_bone, d.bones[d.weapon_bone][0], ", ".join("%d %s" % (b, d.bones[b][0]) for b in d.weapon_bones)))
        if d.kind == "v":
            print("  arm and finger bones (for --hand): " + " ".join(d.bones[b][0] for b in range(len(d.bones)) if b not in d.weapon_bones))
        print("  weapon length %.1f, barrel %s, up %s" % (s["length"], s["barrel"].round(2).tolist(), s["up"].round(2).tolist()))
        print("  muzzle %s, centre %s" % (np.round(s["muzzle"], 1).tolist(), s["centroid"].round(1).tolist()))
        for i, t in enumerate(d.parts.textures):
            print("  picture %d: %s %dx%d%s" % (i, t.name, t.pixels.shape[1], t.pixels.shape[0], " (arms)" if i in d.arm_tex else ""))
        for bi, b in enumerate(d.parts.bodies):
            for mo in b.models:
                print("  body %d %s / %s: %d vertices, %d triangles" % (bi, b.name, mo.name, len(mo.verts), sum(len(me.tris) for me in mo.meshes)))
        return 0
    w = Weapon(a.file)
    print("%s: %d vertices, %d triangles, picture %s" % (os.path.basename(a.file), len(w.src.pos), len(w.src.faces),
                                                        "%dx%d" % w.src.texture.size if w.src.texture else "none"))
    print("  length %.2f, barrel %s, up %s" % (w.length, w.barrel.round(2).tolist(), w.up.round(2).tolist()))
    for n in w.notes:
        print("  note:", n)
    return 0


def cmd_check(a):
    d = Donor(a.donor)
    res = verify.check(open(a.mdl, "rb").read(), d, None)
    for lv, t in res:
        print("%-5s %s" % (lv, t))
    v = verify.verdict(res)
    print(v)
    return 1 if v == "FAIL" else 0


def cmd_families(a):
    for fam, files in sorted(J.all_families(a.donor_dir).items()):
        print("%-12s %s" % (fam, " ".join(sorted(files))))
    return 0


def cmd_selftest(a):
    from . import selftest
    return selftest.run(print)


def cmd_licenses(a):
    for base in (os.path.dirname(os.path.dirname(os.path.abspath(__file__))), getattr(sys, "_MEIPASS", "")):
        p = os.path.join(base, "THIRD_PARTY_LICENSES.txt") if base else ""
        if p and os.path.isfile(p):
            print(open(p, errors="replace").read())
            return 0
    print("THIRD_PARTY_LICENSES.txt was not found")
    return 1


def cmd_version(a):
    print("H9 Weapon Model Maker " + VERSION)
    return 0


def main(argv=None):
    args0 = sys.argv[1:] if argv is None else list(argv)
    if args0 and args0[0] == "mcp":
        from .mcp import main as mcp_main
        return mcp_main(args0[1:])
    ap = argparse.ArgumentParser(prog="h9wm", description="Weapon models (v_, p_, w_) for The Specialists 3.0 from any mesh.")
    sub = ap.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("make", help="build v_/p_/w_ models from a mesh")
    m.add_argument("weapon", help="the mesh: .glb .gltf .obj .fbx .stl .ply .dae")
    m.add_argument("--name", help="weapon name; files become v_<name>.mdl ...")
    m.add_argument("--texture", help="a picture to use instead of the one in the file")
    m.add_argument("--family", help="a bundled donor family (h9wm families)")
    m.add_argument("--donor-dir", help="a folder of donors named v_<x>.mdl, p_<x>.mdl, w_<x>.mdl")
    for k in "vpw":
        m.add_argument("--donor-" + k, help="a donor .mdl for the %s_ model" % k)
    m.add_argument("--variants", default="vpw", help="which to build: any of v p w (default vpw)")
    m.add_argument("--out", default=".", help="output folder; a folder named after the weapon is made inside")
    m.add_argument("--tris", action="append", help="triangle budget, e.g. v=2400,p=1000,w=1200")
    m.add_argument("--texsize", action="append", help="picture size, e.g. v=512,p=256,w=256")
    m.add_argument("--dither", action="store_true", help="dither the 256 colour picture")
    m.add_argument("--brightness", type=float, default=1.0, help="picture brightness, 0.8 darkens a washed out steel")
    m.add_argument("--flip-barrel", action="store_true", help="turn the weapon end for end")
    m.add_argument("--flip-up", action="store_true", help="turn the weapon upside down")
    m.add_argument("--roll", type=int, default=0, help="quarter turns about the barrel")
    m.add_argument("--rot", help="extra turn in degrees about X,Y,Z: 0,0,10")
    m.add_argument("--off", help="extra move in units: 1,0,-0.5 (X forward, Y left, Z up)")
    m.add_argument("--scale", type=float, default=1.0, help="extra scale on top of the automatic fit")
    m.add_argument("--place", action="append", help="per model setting: v:off=1,0,0  p:rot=0,0,5  all:scale=1.1  (flip_barrel, flip_up, roll, scale, rot, off, muzzle)")
    m.add_argument("--project", help="a <name>.h9wm.json written by an earlier make or by the window")
    m.add_argument("--assign", action="append", help="put a piece on a donor bone: v:3=36 (piece 3 of the v_ model on bone 36)")
    m.add_argument("--event", action="append", help="change an event's option text: v:3.0=sound/h9/fire.wav (sequence 3, event 0)")
    m.add_argument("--hand", action="append", metavar="BONE:RX,RY,RZ[,X,Y,Z]",
                   help="turn (degrees) and move (units) an arm or finger bone of the v_ model in every animation: Bone16:20,0,0 (names: h9wm info v_x.mdl)")
    m.add_argument("--hand-anim", action="append", metavar="ANIM:BONE:RX,RY,RZ[,X,Y,Z]",
                   help="the same for one animation only: reload:Bone16:20,0,0 (name, or #number)")
    m.add_argument("--hand-key", action="append", metavar="ANIM@FRAME:BONE:RX,RY,RZ[,X,Y,Z]",
                   help="a keyframe on one frame of one animation: reload@12:Bone16:20,0,0 (blended between keys)")
    m.add_argument("--player", help="a player .mdl that carries the p_ weapon while it is placed (default: none, the p_ donor's own pose)")
    m.add_argument("--player-pose", help="SEQ or SEQ:FRAME of that player's pose to place against (default: the aim pose for the donor's kind of weapon)")
    m.add_argument("--install", help="a game folder (the ts folder or its parent): copy the models to models/<subfolder>")
    m.add_argument("--subfolder", default="h9", help="folder under models for --install (default h9)")
    m.set_defaults(fn=cmd_make)
    i = sub.add_parser("info", help="describe a mesh file or a donor .mdl")
    i.add_argument("file")
    i.set_defaults(fn=cmd_info)
    c = sub.add_parser("check", help="check a built model against its donor")
    c.add_argument("mdl")
    c.add_argument("--donor", required=True)
    c.set_defaults(fn=cmd_check)
    f = sub.add_parser("families", help="list the bundled donor families")
    f.add_argument("--donor-dir")
    f.set_defaults(fn=cmd_families)
    for n, fn in (("selftest", cmd_selftest), ("licenses", cmd_licenses), ("version", cmd_version)):
        sub.add_parser(n).set_defaults(fn=fn)
    a = ap.parse_args(argv)
    try:
        return a.fn(a) or 0
    except (ValueError, OSError) as e:
        print("error: %s" % e, file=sys.stderr)
        return 2
