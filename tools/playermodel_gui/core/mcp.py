"""h9pm mcp: the playermodel tool as a Model Context Protocol server, so an AI client can load a Meshy model, choose a donor and stance,
make the playermodel, tune the fit, look at pictures and save it, with the code the window runs. Start it with:

    h9pm mcp --work <folder> [--game <ts folder>]

--work  where saved models are written (made when it is not there). The server writes nowhere else.
--game  lets the `save` tool also install into the game folder. Without it the server never touches the game.
Meshes, pictures and donors are read from any path the client names. There is no tool that runs code. ASCII only.
"""
from __future__ import annotations

import os
import sys

from core import mcp_protocol as P
from core.session import FIT_NAMES, Session

INSTRUCTIONS = ("Makes Specialists 3.0 playermodels from a 3D mesh (GLB, OBJ) by fitting it onto a donor skeleton. Call `guide` first. "
                "load, make, then look at `render` or `sheet`; tune the fit with `refit` and look again; `check`, then `save`. "
                "With pictures of the character (an image generator's), texture_from_pictures after make paints the picture from them.")

GUIDE = {
    "workflow": ("1. donor (optional): the bundled Action Gordon is the default. Pick another .mdl, or borrow another model's idle stance "
                 "(stance=path, scope body or arms).\n"
                 "2. load: the mesh (.glb .gltf .obj .fbx) and, when it has no picture inside, its base colour picture as texture.\n"
                 "3. make: decimates, fits, skins one bone per vertex, builds the .mdl. triangles about 3600 is typical (the engine limit makes "
                 "the tool lower it itself).\n"
                 "4. render view=compare shows the donor beside the result; view=aligned shows the mesh on the donor's skeleton, skin colours "
                 "every bone. Look at several animations and frames; the stretch=true map shows where the skin tears.\n"
                 "5. refit: change the fit values (below) and look again; it does not decimate again.\n6. check, then save.\n"
                 "Texture from pictures (optional, after make): texture_from_pictures with the image generator's pictures (a sheet from "
                 "h9bmpgen sheet, or front/back/left/right pictures) paints the picture from them instead of the mesh's own; topic "
                 "pictures."),
    "fit": ("Fit values for make params and refit params (units of the donor, 73 tall): z_apex armpit height, clav_z shoulder height, head_z neck "
            "cut, crotch_z crotch height, hip_cone_deg, ankle_mix, ankle_off, arm_turn (1 = turn the arms all the way to the donor's angle, "
            "0 = leave them). scale multiplies the automatic size; turn is quarter turns about Z when the facing was guessed wrong "
            "(the summary says turned). If an arm tears, or a shoulder drags the chest, move z_apex and clav_z a unit or two and render "
            "animation arm poses again."),
    "views": ("render view: input (your mesh as given), donor, aligned (mesh over the donor skeleton), skin (colour by bone; bone=NAME "
              "highlights one), result (the built file, animated), compare (donor and result), all. yaw 90 looks at the front, 0 at the character's left side, 270 at the back. "
              "animation is a name or number from `donor`; frame a number."),
    "stance": ("donor stance=PATH takes the idle (which=idle, all, or a comma list of names or numbers) from another player model so "
               "the playermodel stands like it; scope body takes the whole body, arms only the shoulders and hands."),
    "pictures": ("texture_from_pictures(sheet=NAME_sheet.json) or (front=a.png, back=b.png, left=, right=, angle='135=c.png'): "
                 "the H9 BMP Generator (tools\\bmp_generator, run as its own program) poses the made model like the first picture, fits "
                 "it to each (its own self-repair: the next best poses, the bend, head landmarks) and paints the picture; then the look "
                 "check compares the made model with the PICTURES inside their matte (colour off, bad %, shape off; head = top 16% of "
                 "the figure) and the self-repair tries more picture for the faces that look wrong and a bigger share for the head, "
                 "painting again from the kept fits; a fix is kept only when the score falls by 1% or more. Shape off counts the "
                 "mesh against the picture's outline: a large number there means the mesh service made another shape (or the "
                 "picture's backdrop was cut wrongly), not a texture fault. Dark clothes on a dark backdrop, unusual poses and wrong "
                 "side labels (fix with h9bmpgen sheet --views) are the usual troubles. docs\\CHARACTER_FROM_PICTURES.txt is the "
                 "whole flow."),
    "limits": ("One bone per vertex stretches hips in high kicks: check reports it against the donor's own worst. The donor is a third party "
               "model: see the credits file save writes. Nothing was seen in a game: say so when reporting."),
}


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

    def donor(a):
        if a.get("path") or a.get("stance") or a.get("reset"):
            S.set_donor(a.get("path"), a.get("stance"), a.get("scope", "body"), a.get("which", "idle"))
        i = S.donor_info()
        lines = ["donor %s%s: %d bones" % (i["donor"], " with the stance of %(from)s (%(scope)s, %(which)s)" % i["stance"] if i["stance"] else "", i["bones"])]
        match = (a.get("match") or "").lower()
        rows = [x for x in i["animations"] if match in x["name"].lower()]
        lines += ["%3d %-28s %3d frames %5.1f fps" % (x["index"], x["name"], x["frames"], x["fps"]) for x in rows]
        return "\n".join(lines)

    def load(a):
        r = S.load(a["model"], a.get("texture"), a.get("name"))
        return "loaded %(name)s: %(triangles)d triangles, %(vertices)d vertices. %(notes)s" % {**r, "notes": "; ".join(r["notes"])}

    def _summary(r):
        return ("made %(triangles)d triangles, %(vertices)d vertices, %(bytes)d bytes; scale %(scale)s, turned around: %(turned)s\nfit %(fit)s\n" % r
                + "\n".join(r["log"]))

    def make(a):
        return _summary(S.make(int(a.get("triangles", 3600)), int(a.get("picture", 512)), bool(a.get("dither", False)), a.get("turn"),
                               float(a.get("scale", 1.0)), a.get("params"), bool(a.get("warp", True))))

    def refit(a):
        return _summary(S.refit(a.get("params"), a.get("scale"), a.get("turn")))

    def _kw(a):
        return dict(animation=a.get("animation"), frame=float(a.get("frame", 0)), mode=a.get("mode", "tex"), wire=bool(a.get("wire", False)),
                    skeleton=bool(a.get("skeleton", False)), hitboxes=bool(a.get("hitboxes", False)), stretch=bool(a.get("stretch", False)),
                    bone=a.get("bone", "(all)"), ghost=bool(a.get("ghost", True)))

    def render(a):
        view = a.get("view", "compare")
        png = S.render(view, yaw=float(a.get("yaw", 20)), pitch=float(a.get("pitch", 8)), zoom=float(a.get("zoom", 1)),
                       size=tuple(a.get("size") or [900, 520]), **_kw(a))
        return [P.text("picture: %s view" % view), P.image(png)]

    def sheet(a):
        png = S.sheet(a.get("view", "result"), size=int(a.get("size_each", 340)), **_kw(a))
        return [P.text("four views: front, side, back, three-quarter"), P.image(png)]

    def check(a):
        r = S.check(bool(a.get("holes", True)), int(a.get("poses", 24)))
        lines = [("ok    " if c["ok"] else "FAIL  ") + c["text"] for c in r["checks"]]
        s = r["stretch"]
        lines.append("stretch over %d poses: worst %.1f (donor %.1f), 99%% under %.1f (donor %.1f)" % (s["poses"], s["worst"], s["donor_worst"], s["p99"], s["donor_p99"]))
        lines += ["  worst: %-24s %.1f at frame %d" % (w["animation"], w["stretch"], w["frame"]) for w in r["worst_poses"]]
        h = r.get("see_through_pixels")
        if h:
            lines.append("see-through pixels: %d in all, worst %d in one view (%d poses looked at)%s" % (
                h["total"], h["worst_in_a_view"], h["poses_looked_at"], "; worst at %(animation)s frame %(frame)d from %(yaw)d degrees" % h["worst_pose"] if h["worst_pose"] else ""))
        return "\n".join(lines)

    def texture_from_pictures(a):
        r = S.texture_from_pictures(a.get("sheet"), a.get("front"), a.get("back"), a.get("left"), a.get("right"), a.get("angle"),
                                    bool(a.get("repair", True)))
        lines = [x for x in r["log"] if x.startswith(("self-repair", "  bmpgen: self-repair", "  bmpgen: pose:", "texture from"))]
        for f in r["fits"] or []:
            lines.append("fit %(name)s (%(side)s): overlap %(overlap)s, %(landmarks)d head landmarks" % f)
        lines.append(r["summary"])
        for v in r["look"]["views"]:
            lines.append("  %s (%s): head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, %.1f%% shape off"
                         % (v["picture"], v["side"], v["head"]["colour"], 100 * v["head"]["bad"], 100 * v["head"]["silhouette"],
                            v["body"]["colour"], 100 * v["body"]["bad"], 100 * v["body"]["silhouette"]))
        lines.append("kept by the self-repair: %s. render or sheet to look; save writes it." % (", ".join(r["kept"]) or "nothing"))
        return "\n".join(lines)

    def save(a):
        r = S.save(bool(a.get("path_b")), bool(a.get("sources")), bool(a.get("install")))
        return "saved: %s\nfiles: %s%s" % (r["saved"], ", ".join(r["files"]), "\ninstalled: %s" % r["installed"] if r.get("installed") else "")

    obj = lambda props, req=(): {"type": "object", "properties": props, "required": list(req)}
    fit = {"type": "object", "description": "fit values: " + ", ".join(FIT_NAMES) + ", smooth_rounds, gap"}
    view_props = {
        "view": {"type": "string", "enum": ["input", "donor", "aligned", "skin", "result", "compare", "all"]},
        "animation": {"description": "animation name or number (see donor)"}, "frame": {"type": "number"},
        "yaw": {"type": "number", "description": "degrees round the character: 90 front, 0 side, 270 back (default 20)"}, "pitch": {"type": "number"}, "zoom": {"type": "number"},
        "size": {"type": "array", "items": {"type": "integer"}, "description": "[width, height], default [900, 520]"},
        "mode": {"type": "string", "enum": ["tex", "flat", "normal"]}, "wire": {"type": "boolean"}, "skeleton": {"type": "boolean"},
        "hitboxes": {"type": "boolean"}, "stretch": {"type": "boolean", "description": "result: heat map of how far each vertex stretches"},
        "bone": {"type": "string", "description": "skin view: highlight one bone"}, "ghost": {"type": "boolean", "description": "aligned: the donor as a ghost"}}
    return [
        P.Tool("guide", "How to use this editor: workflow, fit values, views, stance. Read it once; topic picks one section.",
               obj({"topic": {"type": "string"}}), guide),
        P.Tool("donor", "Show the donor (bones, animations; match filters by name). With path, stance or reset it first changes the donor "
                        "(resets the made model): stance borrows another player model's idle.",
               obj({"path": {"type": "string"}, "stance": {"type": "string"}, "scope": {"type": "string", "enum": ["body", "arms"]},
                    "which": {"type": "string"}, "reset": {"type": "boolean"}, "match": {"type": "string"}}), donor),
        P.Tool("load", "Load the 3D mesh (.glb .gltf .obj .fbx). texture is its base colour picture when the file has none inside.",
               obj({"model": {"type": "string"}, "texture": {"type": "string"}, "name": {"type": "string"}}, ["model"]), load),
        P.Tool("make", "Fit the loaded mesh to the donor and build the playermodel (takes a while for big meshes). params are fit values.",
               obj({"triangles": {"type": "integer"}, "picture": {"type": "integer", "description": "texture size, default 512"},
                    "dither": {"type": "boolean"}, "turn": {"type": "integer", "description": "quarter turns about Z"},
                    "scale": {"type": "number"}, "warp": {"type": "boolean"}, "params": fit}), make),
        P.Tool("refit", "Change fit values, scale or turn and rebuild without decimating again. Look at render afterwards.",
               obj({"params": fit, "scale": {"type": "number"}, "turn": {"type": "integer"}}), refit),
        P.Tool("render", "A picture of the current state. Look at it after every change.", obj(view_props), render),
        P.Tool("sheet", "Four views of one pose in one picture: front, side, back, three-quarter.", obj({**view_props, "size_each": {"type": "integer"}}), sheet),
        P.Tool("check", "Verify the built model: engine limits, geometry against the build, skin stretch against the donor, see-through holes.",
               obj({"holes": {"type": "boolean"}, "poses": {"type": "integer"}}), check),
        P.Tool("texture_from_pictures",
               "After make: paint the model's picture from pictures of the character (an image generator's; a sheet from the H9 BMP "
               "Generator, or pictures by side) instead of the mesh's own picture, then check it against the pictures and self-repair. "
               "Answers with the look against the pictures (colour off, bad %, shape off; head and body) and what was kept.",
               obj({"sheet": {"description": "NAME_sheet.json from h9bmpgen sheet (one path or a list)"},
                    "front": {"description": "picture(s) of the front"}, "back": {"description": "picture(s) of the back"},
                    "left": {"description": "picture(s) of his left side (his nose to the picture's left)"},
                    "right": {"description": "picture(s) of his right side"},
                    "angle": {"description": "DEG=PICTURE for any other side (0 front, 90 his left, 180 back, 270 his right)"},
                    "repair": {"type": "boolean", "description": "the self-repair after painting (default true)"}}), texture_from_pictures),
        P.Tool("save", "Write the .mdl, .bmp and credits to the work folder (path_b also compiles with studiomdl); install copies into the game "
                       "when the server was started with --game.",
               obj({"path_b": {"type": "boolean"}, "sources": {"type": "boolean"}, "install": {"type": "boolean"}}), save),
    ]


def main(argv: list) -> int:
    work, game = None, None
    i = 0
    while i < len(argv):
        w = argv[i]
        if w in ("--work", "--game") and i + 1 < len(argv):
            if w == "--work":
                work = argv[i + 1]
            else:
                game = argv[i + 1]
            i += 2
        else:
            raise SystemExit("h9pm mcp --work DIR [--game DIR]   (what is %r?)" % w)
    if not work:
        work = os.path.join(os.path.expanduser("~"), "H9 playermodels")
    os.makedirs(work, exist_ok=True)
    sys.stderr.write("h9pm mcp: work %s, game %s\n" % (work, game or "(none: no install)"))
    P.serve(tools(Session(work, game)), {"name": "h9pm", "version": "1"}, INSTRUCTIONS)
    return 0
