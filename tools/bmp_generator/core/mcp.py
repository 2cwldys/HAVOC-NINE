"""The bmp generator as an MCP server (stdio): an AI that has made pictures of a character turns them into texture sheets here,
and can hand them to the H9 Playermodel Maker's own MCP server (tools\\playermodel_gui, `h9pm mcp`) or project them onto a model.

    h9bmpgen.py mcp [--work DIR]

Tools:
    guide     how the tools fit together
    sheet     pictures of a character (any pose or style, a flat background) -> NAME_sheet.bmp / .png / .json, and the sheet itself
    project   the views of a sheet (or loose pictures with their sides) -> the textures of a model (.mdl, .glb, .obj, .fbx)
    look      a picture written by these tools, to see it

Files go to the work folder (default: "H9 bmp sheets" in the home folder) unless a tool is given an `out` folder.
ASCII only.
"""
from __future__ import annotations

import io
import os
import sys

from PIL import Image

from core import mcp_protocol as P

INSTRUCTIONS = (
    "Texture sheets for GoldSrc character models from pictures. Call `sheet` with the pictures an image generator made of a character "
    "(one picture with several views side by side, or several pictures; a flat background is removed). It answers with the sheet and "
    "a .json saying where each view sits. To texture a model, call `project` with the model and that .json. To make a NEW model from "
    "the character, make the mesh with the H9 Playermodel Maker's MCP server (h9pm: load, make, then texture_from_pictures with this "
    "sheet's .json, then save): it paints the model from the pictures through this program and checks it against them.")

GUIDE = {
    "sheet": "sheet(pictures=[paths], name, size=512, views='front,left,back' optional, masked=false). The views are guessed from each "
             "figure's shape when not given: the narrow figures are side views (left when the head leans to the picture's left), "
             "the one with the most detail in the head is the front. Say views when the guess is wrong.",
    "project": "project(model=path, sheet=path of NAME_sheet.json, out optional, repair=true). The model is posed to match the "
               "first view (the rest pose or a standing animation), fitted to each view, the fits self-repaired (the next best poses, "
               "the bend off, head landmarks: each kept only when the outlines meet better by 1% or more), and its textures "
               "repainted; texels no view sees are filled from the model's own picture. Writes NAME_<texture>.bmp per texture and an "
               ".mdl copy with them in place. The answer ends with the look against the pictures (colour off, bad %, shape off for "
               "the head and the body) and what the self-repair kept.",
    "with the playermodel maker": "h9pm (tools\\playermodel_gui, `h9pm.py mcp`) makes a playermodel from a 3D mesh. Make the "
                                  "mesh elsewhere (an image-to-3D service) from the same pictures, then in h9pm: load, make, "
                                  "texture_from_pictures(sheet=the .json from `sheet`), save. h9pm runs this program to paint the "
                                  "model from the pictures, checks the made model against them and self-repairs. "
                                  "docs\\CHARACTER_FROM_PICTURES.txt is the whole flow.",
}


def _png(path: str, most: int = 768) -> bytes:
    im = Image.open(path)
    im.thumbnail((most, most))
    b = io.BytesIO()
    im.save(b, "PNG")
    return b.getvalue()


def tools(work: str) -> list:
    def guide(a):
        t = (a.get("topic") or "").lower()
        rows = [(k, v) for k, v in GUIDE.items() if t in k] or list(GUIDE.items())
        return "\n\n".join("## %s\n%s" % kv for kv in rows)

    def sheet(a):
        from core import sheet as SH
        lines = []
        out = a.get("out") or work
        views = [v.strip() for v in a["views"].split(",")] if a.get("views") else None
        pics = a["pictures"] if isinstance(a["pictures"], list) else [a["pictures"]]
        name = a.get("name") or os.path.splitext(os.path.basename(pics[0]))[0]
        r = SH.run(pics, out, name, int(a.get("size", 512)), views, bool(a.get("masked", False)), bool(a.get("dither", False)), True,
                   lines.append)
        lay = r["layout"]
        text = "\n".join(lines) + "\nviews: " + "; ".join("%s at %s" % (v["label"], v["box"]) for v in lay["views"]) + \
               "\nfiles: %s" % ", ".join(r["files"][k] for k in ("bmp", "png", "json"))
        return [P.text(text), P.image(_png(r["files"]["png"]))]

    def project(a):
        from core import cli
        lines = []
        out = a.get("out") or os.path.join(work, "projected")
        pics = []
        if a.get("sheet"):
            from core import sheet as SH
            for angle, rgb, alpha, label in SH.pictures_from_sheet(a["sheet"]):
                pics.append(((os.path.basename(a["sheet"]) + ":" + label, rgb, alpha), angle))
        for side in ("front", "back", "left", "right"):
            if a.get(side):
                pics.append((a[side], side))
        if not pics:
            raise ValueError("give `sheet` (a NAME_sheet.json) or pictures as front/back/left/right")
        if not a.get("model"):
            from core import stock as ST
            a["model"] = ST.path()
            a.setdefault("fill", "character")
        r = cli.make(a["model"], pics, out, int(a.get("size", 512)), a.get("fill", "auto"), True, True, a.get("pose", "match"), "auto", True,
                     True, False, a.get("name"), None, lines.append, repair=bool(a.get("repair", True)),
                     upscale=bool(a.get("upscale", False)))
        rp = r["repair"]
        tail = ["self-repair: %s (fit score %.4f, was %.4f)" % ("kept " + ", ".join(rp["kept"]) if rp["kept"] else "nothing kept",
                                                                rp["score"], rp["score_before"])] if rp else ["self-repair: off"]
        return P.text("\n".join(lines + tail) + "\nwrote %d files to %s" % (len(r["written"]), out))

    def look(a):
        p = a["path"]
        if not os.path.isfile(p):
            raise ValueError("no such file: %s" % p)
        return [P.image(_png(p, int(a.get("size", 768))))]

    S = {"type": "string"}
    return [
        P.Tool("guide", "How the tools fit together. topic: sheet, project or 'with the playermodel maker'.",
               {"type": "object", "properties": {"topic": S}}, guide),
        P.Tool("sheet", "Pictures of a character (any pose or art style, a flat background) to its texture sheet: .bmp (8 bit, 256 "
                        "colours), .png and a .json of where each view sits. Answers with the sheet.",
               {"type": "object", "required": ["pictures"], "properties": {
                   "pictures": {"type": "array", "items": S}, "name": S, "out": S, "size": {"type": "integer", "enum": [64, 128, 256, 512, 1024]},
                   "views": {"type": "string", "description": "the views left to right, e.g. front,left,back"},
                   "masked": {"type": "boolean"}, "dither": {"type": "boolean"}}}, sheet),
        P.Tool("project", "The views of a sheet (or pictures by side) painted onto a TS playermodel's textures: the stock TS "
                          "playermodel when no model is given, or a model of your own (.mdl, .glb, .gltf, .obj, .fbx).",
               {"type": "object", "properties": {
                   "model": S, "sheet": S, "front": S, "back": S, "left": S, "right": S, "out": S, "name": S,
                   "size": {"type": "integer"}, "fill": {"type": "string", "enum": ["auto", "own", "surface", "mirror", "character"]},
                   "pose": {"type": "string", "description": "match (default), auto, rest or seq:N:FRAME"},
                   "repair": {"type": "boolean", "description": "the self-repair of the fit: other poses, the bend, head landmarks "
                                                                "(default true)"},
                   "upscale": {"type": "boolean", "description": "enlarge each picture a little first for sharper textures from "
                                                                 "small figures (default false)"}}}, project),
        P.Tool("look", "A picture written by these tools (a sheet, a check picture), to look at.",
               {"type": "object", "required": ["path"], "properties": {"path": S, "size": {"type": "integer"}}}, look),
    ]


def main(argv: list) -> int:
    work = None
    if len(argv) >= 2 and argv[0] == "--work":
        work = argv[1]
    elif argv:
        raise SystemExit("h9bmpgen mcp [--work DIR]   (what is %r?)" % argv[0])
    work = work or os.path.join(os.path.expanduser("~"), "H9 bmp sheets")
    os.makedirs(work, exist_ok=True)
    sys.stderr.write("h9bmpgen mcp: work %s\n" % work)
    P.serve(tools(work), {"name": "h9bmpgen", "version": "1"}, INSTRUCTIONS)
    return 0
