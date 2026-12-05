"""h9upscale mcp: the upscaler as a Model Context Protocol server, so an AI client can collect textures (pictures, maps, WADs, skybox sets),
upscale them with a chosen fidelity, look at a source | Lanczos | model picture and write the results. Start it with:

    h9upscale mcp --work <folder> [--game <ts folder>] [--model <.onnx>] [--tile N]

--work   where results are written (made when it is not there). The server writes nowhere else, except under --game.
--game   the mod folder: WADs are found in it, and the `save` tool may write under its materials folder. Without it the
         server never touches the game.
Pictures and game files are read from any path the client names. There is no tool that runs code. ASCII only.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

from core import mcp_protocol as P
from core.session import DEFAULT_LIMIT, Session

INSTRUCTIONS = ("AI texture upscaler for Specialists 3.0 (GoldSrc) textures. Call `guide` first. add what to upscale, upscale a few and "
                "look at `compare` before doing the lot, then `save`.")

GUIDE = {
    "workflow": ("1. add: pictures, folders (recursive=true for the folders below), a map .bsp (every texture it draws), a map's .res, a .wad, "
                 "or a .txt list of texture names. add_sky: a folder of skybox sets (six faces rt bk lf ft up dn).\n"
                 "2. list: ids, sizes, where each goes in the game.\n"
                 "3. upscale a FEW first (select=[ids or names]) and look at compare. A map holds hundreds: do not run them all to find out the "
                 "fidelity is wrong.\n4. upscale the rest with the setting that looked right, then save."),
    "fidelity": ("fidelity 1.0 is the model alone; lower mixes toward a plain Lanczos enlargement. The model is trained on photographs: on "
                 "fine woven, dithered or pixel-art textures it invents patterns (a mesh came back as diagonal ribbing at 1.0 and as itself, "
                 "sharper, at 0.25). Try 1.0 first for photographic/painted textures, 0.25 to 0.5 for weaves, grates and dithered metal. "
                 "scale 2 and 3 come down from the 4x result, which beats resizing the source by 2 or 3."),
    "drift": ("Every result has a drift: shrink it back to the source size and measure how far it moved. A plain Lanczos scores about 2. "
              "Up to about 6 is the same picture, sharper. Above 8 the model is inventing structure: lower the fidelity and compare again."),
    "compare": ("compare shows the same patch as SOURCE (nearest), LANCZOS and MODEL, at the same size. crop is the patch size in source pixels, "
                "x and y its corner (default the centre), zoom blows it up. Look at an edge, a text, a pattern: that is where it goes wrong."),
    "sky": ("A sky set is upscaled as a set: the four sides are joined into one wrapped strip so no seam shows, and the up and down faces are "
            "padded with the sides beside them. The ring order is read from the pictures; the upscale tool reports whether it was joined. "
            "max_drift mixes a face back toward Lanczos when the model would move it further than that. Sky faces are written as 24-bit TGA."),
    "saving": ("save folder=NAME writes png or tga files named after the sources into <work>/NAME (a sky face keeps the engine's name). "
               "To get something the player can copy straight over the game's ts folder and play (host_allow_materials 2), use "
               "ts_folder=NAME: it writes <work>/NAME/materials/... in the layout the engine reads: a map's textures under "
               "maps/<map>.bsp/<name> (or common/ with per_map=false when adding), a WAD's and a list's under common/, decals under decals/, "
               "sky faces as TGA under gfx/env. into_game=true writes the same layout straight into the game's ts folder and needs the "
               "server started with --game."),
    "limits": "Nothing was seen in a game: say so when reporting. Textures from other mods or sites have their own licences.",
}


def tools(session: Session, work: str, game: str | None) -> list:
    S = session
    state = {"per_map": True}

    def guide(a):
        t = a.get("topic")
        if not t:
            return "\n\n".join("## %s\n%s" % (k, v) for k, v in GUIDE.items())
        for k, v in GUIDE.items():
            if t.lower() in k:
                return "## %s\n%s" % (k, v)
        return "topics: " + ", ".join(GUIDE)

    def add(a):
        paths = a.get("paths") or []
        if isinstance(paths, str):
            paths = [paths]
        if not paths:
            raise ValueError("paths is empty")
        r = S.add(paths, per_map=bool(a.get("per_map", True)), recursive=bool(a.get("recursive", False)))
        return "%d new, %d already in the list, %d skipped; %d in all%s" % (
            r["added"], r["already_in_the_list"], r["skipped"], r["total"], ("\nnotes: " + "; ".join(r["notes"])) if r["notes"] else "")

    def add_sky(a):
        r = S.add_sky(a["folder"])
        return "sky sets added: %s%s%s" % (", ".join(r["sets"]) or "none",
                                          "; incomplete (left out): " + ", ".join(r["incomplete"]) if r["incomplete"] else "",
                                          "; unreadable or not square: " + ", ".join(r["unreadable_or_not_square"]) if r["unreadable_or_not_square"] else "")

    def list_(a):
        rows = S.rows(a.get("match"), int(a.get("limit", 100)))
        lines = ["%4d  %-30s %-10s %-8s %s" % (x["id"], x["name"][:30], x["size"], x["state"] + ("" if x["drift"] is None else " d%.1f" % x["drift"]),
                                                (x["goes_to"][0] if x["goes_to"] else x["source"])[:60]) for x in rows]
        return "\n".join(lines) + "\n%d shown of %d" % (len(rows), len(S.items)) if rows else "the list is empty (the add tool)"

    def upscale(a):
        r = S.upscale(a.get("select"), float(a.get("fidelity", 1.0)), int(a.get("scale", 4)), float(a.get("max_drift", DEFAULT_LIMIT)),
                      a.get("limit"))
        lines = ["upscaled %(done)d of %(of)d in %(seconds)s s on %(provider)s" % r] + ["sky " + n for n in r["sky"]]
        if r["most_changed"]:
            lines.append("most changed: %(name)s, drift %(drift)s" % r["most_changed"])
        lines.append(r["note"])
        return "\n".join(lines)

    def compare(a):
        png = S.compare(a["select"], int(a.get("crop", 96)), a.get("x"), a.get("y"), a.get("zoom"))
        it = S.select(a["select"])[0]
        return [P.text("%s: drift %.2f%s" % (it.name, it.drift, "" if it.blend is None else ", sky model share %.2f" % it.blend)), P.image(png)]

    def save(a):
        if a.get("into_game"):
            if not game:
                raise ValueError("the server was started without --game, so it may not write into the game")
            r = S.save(a.get("select"), None, game, a.get("format", "png"))
        elif a.get("ts_folder"):
            # a ts-shaped folder under the work folder: <work>/<name>/materials/... , ready to copy over the game's ts folder
            sub = str(a["ts_folder"])
            if os.path.isabs(sub) or ".." in Path(sub).parts:
                raise ValueError("ts_folder is a name under the work folder, not a path")
            r = S.save(a.get("select"), None, str(Path(work) / sub), a.get("format", "png"))
        else:
            sub = str(a.get("folder") or "upscaled")
            if os.path.isabs(sub) or ".." in Path(sub).parts:
                raise ValueError("folder is a name under the work folder, not a path")
            r = S.save(a.get("select"), str(Path(work) / sub), None, a.get("format", "png"))
        return "wrote %d file(s) to %s%s\n%s" % (r["written"], r["to"], ("\n" + r["note"]) if r["note"] else "", "\n".join(r["files"]))

    obj = lambda props, req=(): {"type": "object", "properties": props, "required": list(req)}
    sel = {"description": "what: a list of ids, names, globs (wall*) or sky set names; leave out for all",
           "type": "array", "items": {"type": ["string", "integer"]}}
    return [
        P.Tool("guide", "How to use this: workflow, fidelity, drift, compare, skies, saving. Read it once; topic picks one section.",
               obj({"topic": {"type": "string"}}), guide),
        P.Tool("add", "Add textures: pictures, folders, a map (.bsp), a map's .res, a WAD, a texture-name list (.txt). Duplicates by pixels are dropped.",
               obj({"paths": {"type": "array", "items": {"type": "string"}}, "recursive": {"type": "boolean"},
                    "per_map": {"type": "boolean", "description": "a map's textures go to that map only (default) or to common"}}, ["paths"]), add),
        P.Tool("add_sky", "Add every complete skybox set (rt bk lf ft up dn) found in a folder.", obj({"folder": {"type": "string"}}, ["folder"]), add_sky),
        P.Tool("list", "The textures: id, name, size, state, drift, where each goes in the game.",
               obj({"match": sel, "limit": {"type": "integer"}}), list_),
        P.Tool("upscale", "Upscale the selected textures (a sky set as a set). Do a few first and look at compare.",
               obj({"select": sel, "fidelity": {"type": "number", "description": "0..1, default 1 (model alone)"},
                    "scale": {"type": "integer", "enum": [2, 3, 4]}, "max_drift": {"type": "number", "description": "sky faces, default 6.5, 0 = off"},
                    "limit": {"type": "integer", "description": "at most this many"}}), upscale),
        P.Tool("compare", "A picture of one upscaled texture: source, plain Lanczos and the model's result, the same patch. Look at it before the rest.",
               obj({"select": {"type": ["string", "integer"], "description": "one id or name"}, "crop": {"type": "integer"}, "x": {"type": "integer"},
                    "y": {"type": "integer"}, "zoom": {"type": "integer"}}, ["select"]), compare),
        P.Tool("save", "Write the upscaled textures: flat into a folder under the work folder (folder), as a ts-shaped materials tree to copy over "
                       "the game (ts_folder), or straight into the game (into_game, needs --game). format png or tga.",
               obj({"select": sel, "folder": {"type": "string", "description": "flat files into <work>/folder"},
                    "ts_folder": {"type": "string", "description": "a ts-shaped tree <work>/NAME/materials/..., ready to copy over ts"},
                    "format": {"type": "string", "enum": ["png", "tga"]},
                    "into_game": {"type": "boolean", "description": "the same tree straight into the game's ts folder (needs --game)"}}), save),
    ]


def main(argv: list, default_model) -> int:
    work, game, model, tile = None, None, None, 256
    i = 0
    while i < len(argv):
        w = argv[i]
        if w in ("--work", "--game", "--model", "--tile") and i + 1 < len(argv):
            v = argv[i + 1]
            if w == "--work":
                work = v
            elif w == "--game":
                game = v
            elif w == "--model":
                model = v
            else:
                tile = int(v)
            i += 2
        else:
            raise SystemExit("h9upscale mcp [--work DIR] [--game TS] [--model F] [--tile N]   (what is %r?)" % w)
    work = work or os.path.join(os.path.expanduser("~"), "H9 upscaled")
    os.makedirs(work, exist_ok=True)
    sys.stderr.write("h9upscale mcp: work %s, game %s\n" % (work, game or "(none: no install)"))
    S = Session(model or default_model(), tile=tile, game=game)
    P.serve(tools(S, work, game), {"name": "h9upscale", "version": "1"}, INSTRUCTIONS)
    return 0
