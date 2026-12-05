"""h9wm mcp: the weapon tool as a Model Context Protocol server, so an AI client can load a weapon, pick a donor, place it in the hands,
pose the fingers, look at pictures and build it, with the code the window runs. Start it with:

    h9wm mcp --work <folder> [--library <folder>]... [--game <ts folder>]

--work     where saved models are written (made when it is not there). The server writes nowhere else.
--library  a folder of v_, p_ and w_ models to use as donors (the game's ts\\models); may be repeated.
--game     lets the `save` tool also install into the game folder. Without it the server never touches the game.
Weapon meshes, pictures and player models are read from any path the client names. There is no tool that runs code. ASCII only.
"""
from __future__ import annotations

import os

from . import mcp_protocol as P
from .session import Session

INSTRUCTIONS = ("Makes Specialists 3.0 weapon models (v_ view, p_ player, w_ world) from any weapon mesh. Call `guide` first. Load a weapon "
                "with a donor family, place it, look at `render` or `sheet` after every change, pose the hands with `hands`, then `check` and `save`.")

GUIDE = {
    "workflow": ("1. donors: list the donor families (a pistol for a pistol, an akimbo family for dual pistols, a rifle/SMG/M60 family for a "
                 "rifle, shotgun, knife, katana). donor_info lists a family's animations and the arm and finger bones.\n"
                 "2. load: the weapon mesh (.obj .fbx .glb .stl .ply .dae .mdl, or a stock weapon like v_ak47) with family=...\n"
                 "3. place: variant v (first person), p (player's hand) or w (ground). The fit starts the weapon on the donor's weapon; change "
                 "off/rot/scale/flips/roll and use grip to put the part the hand holds onto the donor's hand.\n"
                 "4. render or sheet after each change and look at it. view=place shows yours, result shows the built file.\n"
                 "5. hands: pose finger and arm bones of the v_ model.\n6. check builds and verifies; save writes the files."),
    "axes": ("Placement numbers are in the donor's units: x forward, y left, z up. off moves, rot turns (degrees about x, y, z through the "
             "weapon's centre), scale multiplies the automatic fit. flip_barrel turns the muzzle the other way, flip_up turns it upside down, "
             "roll is quarter turns about the barrel. add=true adds to the current values instead of replacing them."),
    "grip": ("place grip={\"along\":0.3,\"height\":0.15}: along runs from the weapon's rear (0) to its muzzle end (1), height from its bottom (0) "
             "to its top (1). The vertex nearest that spot is moved onto the donor's hand (v_ and p_ donors). For a pistol use about "
             "along 0.35 height 0.1; for a rifle the pistol grip is about along 0.3 height 0.1."),
    "hands": ("hands edit={\"all\":{\"Bone16\":[x,y,z,rx,ry,rz]},\"animations\":{\"reload\":{\"Bone17\":[...]}},\"keys\":{\"reload\":{\"12\":{\"Bone16\":[...]}}}}. "
              "Angles in degrees, moves in units, added to the bone in every frame of every animation (all), one animation (animations) or "
              "keyframes blended between frames (keys). Bone and animation names come from donor_info. The layers add up. clear=true removes "
              "the pose. Look at a finger with render bones=true."),
    "animations": ("render takes animation as a name or number and frame as a number. v_ and w_ donors play their own animations; the p_ model "
                   "plays a player's (aim_onehanded, aim_twohanded, aim_akimbo, katana_idle, knife_idle, shoot_onehanded, relo_twohanded ...)."),
    "limits": "Models take 2048 vertices each; the tool lowers triangles itself. Nothing was seen in a game: say so when reporting.",
}


def _f(v, d=None):
    return d if v is None else v


def tools(session: Session) -> list:
    S = session

    def guide(a):
        t = a.get("topic")
        if not t:
            return "\n\n".join("## %s\n%s" % (k, v) for k, v in GUIDE.items())
        for k, v in GUIDE.items():
            if t.lower() in k:
                return "## %s\n%s" % (k, v)
        return "topics: " + ", ".join(GUIDE)

    def donors(a):
        rows = S.donor_list(a.get("match", ""))
        return "\n".join("%-16s %-4s %s" % (r["family"], r["has"], (", ".join(r["v_animations"]) if isinstance(r.get("v_animations"), list) else r.get("v_animations", "")))
                         for r in rows) or "no donor matches"

    def donor_info(a):
        i = S.donor_info(a["family"], a.get("variant", "v"))
        lines = ["%s_%s: %s, weapon bone %s, weapon length %s, muzzle %s" % (i["variant"], i["family"], i["file"], i["weapon_bone"], i["weapon_length"], i["muzzle"])]
        if "grip_point" in i:
            lines.append("grip point (the trigger hand): %s" % i["grip_point"])
        lines.append("animations: " + ", ".join("%d %s (%d frames)" % (x["index"], x["name"], x["frames"]) for x in i["animations"]))
        if "arm_and_finger_bones" in i:
            lines.append("arm and finger bones: " + " ".join(i["arm_and_finger_bones"]))
        return "\n".join(lines)

    def load(a):
        r = S.load(a["weapon"], a.get("family"), a.get("texture"), a.get("name"), a.get("donors"), a.get("player"))
        return "loaded %(name)s: %(triangles)d triangles, %(vertices)d vertices, length %(length)s. family %(family)s, donors %(donors)s. %(notes)s" % {
            **r, "notes": "; ".join(r["notes"])}

    def donor(a):
        r = S.set_donor(a.get("family"), a.get("donors"))
        return "donor %(family)s: %(donors)s (placements reset)" % r

    def place(a):
        r = S.place(a["variant"], a.get("off"), a.get("rot"), a.get("scale"), a.get("flip_barrel"), a.get("flip_up"), a.get("roll"), a.get("grip"),
                    bool(a.get("auto_fit")), bool(a.get("add")))
        return "%(variant)s_ placement: off %(off)s rot %(rot)s scale %(scale)s flip_barrel %(flip_barrel)s flip_up %(flip_up)s roll %(roll)s. %(grip)s" % r

    def hands(a):
        r = S.set_hands(a.get("edit"), bool(a.get("clear")))
        return "hands now: %s" % (r["hands"] or "none")

    def _kw(a):
        size = a.get("size") or [640, 400]
        return dict(animation=a.get("animation"), frame=float(_f(a.get("frame"), 0)), mode=a.get("mode", "tex"), wire=bool(a.get("wire", False)),
                    ghost=bool(a.get("ghost", True)), bones=bool(a.get("bones", False)), focus=a.get("focus", "weapon")), size

    def render(a):
        kw, size = _kw(a)
        png = S.render(a.get("variant", "v"), a.get("view", "place"), yaw=float(_f(a.get("yaw"), 20)), pitch=float(_f(a.get("pitch"), 10)),
                       zoom=float(_f(a.get("zoom"), 1)), size=tuple(size), **kw)
        return [P.text("picture of %s_ (%s view)" % (a.get("variant", "v"), a.get("view", "place"))), P.image(png)]

    def sheet(a):
        kw, size = _kw(a)
        png = S.sheet(a.get("variant", "v"), a.get("view", "place"), size=int(_f(a.get("size_each"), 360)), **kw)
        return [P.text("four views: three-quarter, side, top, front"), P.image(png)]

    def check(a):
        r = S.build(a.get("variants", "vpw"))
        lines = []
        for k, v in r.items():
            lines.append("%s_ %s: %d bytes, %d triangles, %d vertices, picture %s" % (k, v["verdict"], v["bytes"], v["triangles"], v["vertices"], v["picture"]))
            lines += ["   " + p for p in v["problems"]]
        return "\n".join(lines)

    def save(a):
        r = S.save(a.get("variants", "vpw"), bool(a.get("install")))
        return "saved:\n" + "\n".join(r["saved"]) + "\nverdicts: %s" % r["verdicts"] + ("\ninstalled: %s" % r["installed"] if r.get("installed") else "")

    obj = lambda props, req=(): {"type": "object", "properties": props, "required": list(req)}
    num3 = {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}
    view_props = {
        "variant": {"type": "string", "enum": ["v", "p", "w"], "description": "v_ first person, p_ player, w_ world"},
        "view": {"type": "string", "enum": ["place", "result"], "description": "place: your weapon in the donor; result: the built file read back"},
        "animation": {"description": "animation name or number (default the first, or the player's aim pose for p)"},
        "frame": {"type": "number"}, "yaw": {"type": "number"}, "pitch": {"type": "number"}, "zoom": {"type": "number"},
        "size": {"type": "array", "items": {"type": "integer"}, "description": "[width, height], default [640, 400]"},
        "mode": {"type": "string", "enum": ["tex", "flat", "normal"]}, "wire": {"type": "boolean"}, "ghost": {"type": "boolean", "description": "the donor's own weapon as a blue ghost"},
        "bones": {"type": "boolean", "description": "draw the arm skeleton (v_)"}, "focus": {"type": "string", "enum": ["weapon", "all"]}}
    return [
        P.Tool("guide", "How to use this editor: workflow, axes, grip, hands, animations. Read it once; topic picks one section.",
               obj({"topic": {"type": "string"}}), guide),
        P.Tool("donors", "The donor weapon families (which of v_ p_ w_ each has, and the v_ animations). match filters by name.",
               obj({"match": {"type": "string"}}), donors),
        P.Tool("donor_info", "One donor: animations with frames, the arm and finger bones, grip point, weapon bone and length.",
               obj({"family": {"type": "string"}, "variant": {"type": "string", "enum": ["v", "p", "w"]}}, ["family"]), donor_info),
        P.Tool("load", "Load a weapon mesh (path, or a stock one like v_ak47) and optionally choose the donor family. Resets placements.",
               obj({"weapon": {"type": "string"}, "family": {"type": "string"}, "texture": {"type": "string"}, "name": {"type": "string"},
                    "donors": {"type": "object", "description": "{v|p|w: path to a donor .mdl}"}, "player": {"type": "string", "description": "player .mdl that carries p_"}},
                   ["weapon"]), load),
        P.Tool("donor", "Choose or change the donor family (or explicit donor .mdl paths). Resets placements and hands.",
               obj({"family": {"type": "string"}, "donors": {"type": "object"}}), donor),
        P.Tool("place", "Place the weapon in one model: off (move), rot (turn), scale, flips, roll, grip (snap the held part onto the donor's hand), "
                        "auto_fit (start over), add (relative instead of absolute).",
               obj({"variant": {"type": "string", "enum": ["v", "p", "w"]}, "off": num3, "rot": num3, "scale": {"type": "number"}, "flip_barrel": {"type": "boolean"},
                    "flip_up": {"type": "boolean"}, "roll": {"type": "integer"}, "grip": {"type": "object", "description": "{along: 0..1, height: 0..1}"},
                    "auto_fit": {"type": "boolean"}, "add": {"type": "boolean"}}, ["variant"]), place),
        P.Tool("hands", "Pose arm and finger bones of the v_ model: all animations, one animation, or keyframes. Angles in degrees. See guide hands.",
               obj({"edit": {"type": "object"}, "clear": {"type": "boolean"}}), hands),
        P.Tool("render", "A picture of the current state (your weapon in the donor's hands, or the built file). Look at it after every change.",
               obj(view_props), render),
        P.Tool("sheet", "Four views of one pose in one picture: three-quarter, side, top, front.", obj({**view_props, "size_each": {"type": "integer"}}), sheet),
        P.Tool("check", "Build the models in memory and verify them (donor data, engine limits, hands, placement). Writes nothing.",
               obj({"variants": {"type": "string", "description": "e.g. v, vp, vpw"}}), check),
        P.Tool("save", "Build, verify and write the models, pictures, credits and project file to the work folder; install copies them into the game "
                       "when the server was started with --game.",
               obj({"variants": {"type": "string"}, "install": {"type": "boolean"}}), save),
    ]


def main(argv: list) -> int:
    work, library, game = None, [], None
    i = 0
    while i < len(argv):
        w = argv[i]
        if w in ("--work", "--library", "--game") and i + 1 < len(argv):
            v = argv[i + 1]
            if w == "--work":
                work = v
            elif w == "--library":
                library.append(v)
            else:
                game = v
            i += 2
        else:
            raise SystemExit("h9wm mcp --work DIR [--library DIR]... [--game DIR]   (what is %r?)" % w)
    if not work:
        work = os.path.join(os.path.expanduser("~"), "H9 weapons")
    os.makedirs(work, exist_ok=True)
    import sys
    sys.stderr.write("h9wm mcp: work %s, library %s, game %s\n" % (work, library or "(bundled)", game or "(none: no install)"))
    P.serve(tools(Session(work, library, game)), {"name": "h9wm", "version": "1"}, INSTRUCTIONS)
    return 0
