"""The model generator as an MCP server (stdio), for an AI client: pictures of a character in, a playermodel out.

    h9modelgen.py mcp [--work DIR] [--game TS_DIR]

Tools:
    guide     how it works and what to read in its answers
    make      pictures -> the carved, textured mesh and the .mdl on The Specialists' skeleton (or a donor's); answers with the
              numbers, the files and a picture of the made model
    finish    a --shape blender make's NAME.blend, fixed by hand (in a live Blender, e.g. through the Blender MCP), made again
    views     only the figures and their guessed sides (fast): to check the sides before a make
    look      a picture this tool wrote (a preview, a check picture, a texture)

The protocol is the BMP generator's (core/mcp_protocol.py), imported. Files are written to the work folder (default "H9 models"
in the home folder) unless a tool is given an `out` folder. There is no tool that runs code.
ASCII only.
"""
from __future__ import annotations

import io
import os
import sys

from PIL import Image

from mg import paths

paths.bmpgen()
from core import mcp_protocol as P  # noqa: E402

INSTRUCTIONS = (
    "Makes a GoldSrc / The Specialists playermodel from pictures of a character (an image generator's turnaround: the same "
    "character from several sides on a flat backdrop). Call `views` first with the pictures to see which side each figure was "
    "taken for; if a side is wrong, give `views` to `make` in reading order. `make` carves the body from the outlines, paints "
    "it from the same pictures and writes the .mdl on the game's own skeleton and animations (or a donor's). No donor is needed.")

GUIDE = {
    "workflow": "1 views(pictures=[...]) -> the sides guessed per figure, in reading order (rows top to bottom, left to right). "
                "2 make(pictures=[...], name=..., views='front,front-right,right,back,back-right' when the guess was wrong). "
                "Read 'outlines against the pictures' (0.9 and up is a good carve), 'look against the pictures' (colour off a few "
                "units and bad a few percent is good), 'pose' and 'check PASS'. Do not repeat a make hoping for another result: it "
                "is deterministic.",
    "pictures": "The whole figure standing, the same pose in every view, no perspective, a flat backdrop that differs from the "
                "character. Front, a front three quarter, a side, back and a back three quarter is a good set: the three quarter "
                "views carve the most. The figures are scaled to one height and stand on one line.",
    "limits": "The body is a visual hull: the largest body that fits every outline. A hollow no view sees through stays filled: "
              "under arms hanging against the body, between legs that overlap in every view, the inside of a coat. Arms held "
              "away from the body and legs apart carve best. The model is bound in the skeleton's pose most like the pictures "
              "(its outline overlap is reported): pictures in a T-pose or holding a weapon bind worse.",
    "skeleton": "No donor: The Specialists' own models\\player.mdl (34 bones, 171 animations) from the game folder (--game) or "
                "the repository's copy. A donor .mdl gives its skeleton and every animation instead; the made body replaces its "
                "body 0 and every other submodel is emptied.",
    "blender": "shape='blender' (needs Blender and MakeHuman's base body: setup --with-blender): MakeHuman's base human is fitted "
               "to the pictures (its sliders, then its outline in every view), bound to the skeleton with MakeHuman's own "
               "weights (weights='auto': Blender's automatic weights) and cut down in Blender, run in the background. It is "
               "clean all round where the carving is a hull, and it writes NAME.blend beside the .mdl. To fix it by hand: open "
               "NAME.blend in Blender (the Blender MCP, rust-blender-mcp, drives a live Blender), change the mesh or its vertex "
               "groups (one per bone, named as the skeleton's), keep the armature, save, then finish(blend=..., pictures, the "
               "same name and out): the mesh and weights are taken as they are and painted from the pictures again.",
}


def _png(path: str, most: int = 768) -> bytes:
    im = Image.open(path)
    im.thumbnail((most, most))
    b = io.BytesIO()
    im.convert("RGB").save(b, "PNG")
    return b.getvalue()


def tools(work: str, game: str | None) -> list:
    def guide(a):
        t = (a.get("topic") or "").lower()
        rows = [(k, v) for k, v in GUIDE.items() if t in k] or list(GUIDE.items())
        return "\n\n".join("## %s\n%s" % kv for kv in rows)

    def _pictures(a):
        pics = a["pictures"] if isinstance(a["pictures"], list) else [a["pictures"]]
        for p in pics:
            if not os.path.isfile(p):
                raise ValueError("no such file: %s" % p)
        return pics

    def views(a):
        from mg import views as VW
        lines = []
        vs = VW.from_pictures(_pictures(a), [v.strip() for v in a["views"].split(",")] if a.get("views") else None, lines.append)
        return "\n".join(lines + ["%d: %s (%s), %dx%d px" % (i, v.label, v.source, v.rgb.shape[1], v.rgb.shape[0])
                                  for i, v in enumerate(vs)])

    def make(a):
        from mg import pipeline as PL
        lines = []
        pics = _pictures(a)
        out = a.get("out") or os.path.join(work, PL.safe_name(a.get("name") or os.path.splitext(os.path.basename(pics[0]))[0]))
        r = PL.make(pics, out, a.get("name"), [v.strip() for v in a["views"].split(",")] if a.get("views") else None,
                    int(a.get("triangles", 2000)), int(a.get("size", 512)), int(a.get("voxels", 160)), 72.0, a.get("donor"),
                    a.get("game") or game, a.get("pose", "match"), bool(a.get("mdl", True)), bool(a.get("even_light", True)),
                    a.get("fill", "mirror"), True, False, True, lines.append, repair=bool(a.get("repair", True)),
                    shape=a.get("shape", "carve"), compare=bool(a.get("compare", True)), device=a.get("device", "auto"),
                    part_outlines=bool(a.get("parts", True)), parts_dir=a.get("parts_dir"),
                    weights=a.get("weights", "makehuman"), from_blend=a.get("blend"),
                    polish=float(a.get("polish", 0.0)), focus=str(a.get("focus", "")))
        from mg import checks as CK
        lines += CK.matte_lines(r["views"]) + [CK.backdrop_line(r)] + ([r["guessed"]] if r.get("guessed") else []) + [CK.summary(r.get("checks") or [])]
        text = "\n".join(lines) + "\nfiles:\n" + "\n".join("  %s: %s" % kv for kv in r["files"].items())
        parts = [P.text(text)]
        for k in ("compare_pictures", "compare_walk", "preview_sides", "preview", "preview_walk"):
            if k in r["files"]:
                parts.append(P.image(_png(r["files"][k])))
        return parts

    def finish(a):
        if not a.get("blend") or not os.path.isfile(a["blend"]):
            raise ValueError("no such .blend: %s" % a.get("blend"))
        return make(dict(a, shape="blender"))

    def look(a):
        p = a["path"]
        if not os.path.isfile(p):
            raise ValueError("no such file: %s" % p)
        return [P.image(_png(p, int(a.get("size", 768))))]

    S = {"type": "string"}
    pics = {"type": "array", "items": S, "description": "pictures (or a NAME_sheet.json from h9bmpgen sheet)"}
    return [
        P.Tool("guide", "How it works. topic: workflow, pictures, limits, skeleton, blender.", {"type": "object", "properties": {"topic": S}}, guide),
        P.Tool("views", "The figures on the pictures and the side guessed for each, in reading order (fast; nothing written).",
               {"type": "object", "required": ["pictures"], "properties": {"pictures": pics, "views": S}}, views),
        P.Tool("make", "Pictures of a character -> a playermodel: the body carved from the outlines, painted from the pictures, "
                       "on The Specialists' skeleton and animations (or a donor's). Answers with the numbers, the files and a "
                       "picture of the model.",
               {"type": "object", "required": ["pictures"], "properties": {
                   "pictures": pics, "name": S, "out": S,
                   "views": {"type": "string", "description": "sides in reading order, e.g. front,front-right,right,back,back-right"},
                   "triangles": {"type": "integer"}, "size": {"type": "integer", "enum": [128, 256, 512]},
                   "voxels": {"type": "integer"}, "donor": {"type": "string", "description": "optional: a playermodel whose "
                                                                                          "skeleton and animations to take"},
                   "game": {"type": "string", "description": "the game's ts folder (for its models/player.mdl)"},
                   "pose": {"type": "string", "description": "match (default), rest, seq:N or an animation's name"},
                   "mdl": {"type": "boolean", "description": "false: only the mesh and its texture"},
                   "even_light": {"type": "boolean"}, "fill": {"type": "string", "enum": ["mirror", "surface"]},
                   "repair": {"type": "boolean", "description": "the self-repair of the mesh, rig and texture (default true)"},
                   "polish": {"type": "number", "description": "minutes of extra local mending of the bones after the self-repair "
                                                               "(default 0: none; numpy only, no network, no model download)"},
                   "focus": {"type": "string", "description": "animation name words to mend for, comma separated (walk,run,crouch)"},
                   "shape": {"type": "string", "enum": ["carve", "triposr", "blender", "auto"],
                             "description": "the body: carve (default, from the outlines), triposr (TripoSR's guess cut to the "
                                            "outlines, when installed), blender (a body fitted to the pictures and bound in "
                                            "Blender; guide topic blender), auto (triposr when installed)"},
                   "weights": {"type": "string", "enum": ["makehuman", "auto"],
                               "description": "with shape blender: makehuman (default, MakeHuman's own weights on the "
                                              "skeleton's bones) or auto (Blender's automatic weights)"},
                   "device": {"type": "string", "enum": ["auto", "gpu", "cpu"],
                              "description": "where TripoSR runs: auto (default: the graphics card under a cap of half its "
                                             "memory when there is one, else the processor), gpu, cpu"},
                   "parts": {"type": "boolean", "description": "the part outlines (default true): the arms are parted "
                                                               "from the body along them"},
                   "parts_dir": {"type": "string", "description": "a folder of corrected NAME_parts_<view>.png maps"},
                   "compare": {"type": "boolean", "description": "with TripoSR, make the carving-only model beside it and the "
                                                                 "comparison pictures (default true)"}}}, make),
        P.Tool("finish", "A shape='blender' make's NAME.blend, fixed by hand and saved, made again: its mesh and weights as "
                         "they are, painted from the pictures, the .mdl rewritten. Give the same pictures, name and out as "
                         "that make.",
               {"type": "object", "required": ["blend", "pictures"], "properties": {
                   "blend": {"type": "string", "description": "the NAME.blend"}, "pictures": pics, "name": S, "out": S,
                   "views": S, "game": S, "donor": S}}, finish),
        P.Tool("look", "A picture this tool wrote (NAME_preview.png, a check picture, the texture), to look at.",
               {"type": "object", "required": ["path"], "properties": {"path": S, "size": {"type": "integer"}}}, look),
    ]


def main(argv: list) -> int:
    work, game = None, None
    i = 0
    while i < len(argv):
        if argv[i] == "--work" and i + 1 < len(argv):
            work = argv[i + 1]
            i += 2
        elif argv[i] == "--game" and i + 1 < len(argv):
            game = argv[i + 1]
            i += 2
        else:
            raise SystemExit("h9modelgen mcp [--work DIR] [--game TS_DIR]   (what is %r?)" % argv[i])
    work = work or os.path.join(os.path.expanduser("~"), "H9 models")
    os.makedirs(work, exist_ok=True)
    sys.stderr.write("h9modelgen mcp: work %s\n" % work)
    P.serve(tools(work, game), {"name": "h9modelgen", "version": "1"}, INSTRUCTIONS)
    return 0
