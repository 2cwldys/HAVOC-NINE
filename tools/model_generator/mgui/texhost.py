"""The texture editor for a made model, in a process of its own: the H9 Playermodel Maker's Texture editor
(tools\\playermodel_gui\\ui\\texedit.py, used as it is, read only) on NAME.obj and NAME.png from a make's folder. "Apply to
the model" writes NAME.png back; the window then puts it in NAME.mdl (smak.retexture).

    python -m mgui.texhost FOLDER NAME

A process of its own because the Playermodel Maker's modules (its ui and core packages) and the BMP Generator's (core)
have the same names.
ASCII only.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent.parent
PMG = HERE.parent / "playermodel_gui"


def read_obj(path):
    """(pos (n, 3) in the made model's frame: z up, facing -y; uv (n, 2) from the top left; faces (t, 3)) of NAME.obj, which the
    make writes Y up facing +Z with one uv per point."""
    vs, vts, faces = [], [], []
    for line in open(path, encoding="ascii", errors="replace"):
        b = line.split()
        if not b:
            continue
        if b[0] == "v":
            vs.append([float(x) for x in b[1:4]])
        elif b[0] == "vt":
            vts.append([float(x) for x in b[1:3]])
        elif b[0] == "f":
            faces.append([int(x.split("/")[0]) - 1 for x in b[1:4]])
    P = np.array(vs)
    pos = np.stack([P[:, 0], -P[:, 2], P[:, 1]], axis=1) if len(P) else np.zeros((0, 3))     # the .obj's (x, z, -y) back
    uv = np.array(vts) if len(vts) == len(vs) else np.zeros((len(vs), 2))
    uv[:, 1] = 1.0 - uv[:, 1]
    return pos, uv, np.array(faces, dtype=np.int64)


class Host:
    def __init__(self, root, folder, name):
        self.root, self.folder, self.name = root, folder, name
        self.app_title = "H9 Model Generator"

    def edit_apply(self, kind, payload):
        if kind == "paint" and "picture" in payload:
            Image.fromarray(np.asarray(payload["picture"], dtype=np.uint8)).save(os.path.join(self.folder, self.name + ".png"))
            print("saved", flush=True)
        self.root.after(200, self.root.destroy)


def main(argv) -> int:
    folder, name = argv[0], argv[1]
    if not PMG.is_dir():
        print("the H9 Playermodel Maker (tools\\playermodel_gui) is not beside this tool", file=sys.stderr)
        return 1
    sys.path.insert(0, str(PMG))
    import tkinter as tk
    from ui import theme
    from ui.texedit import TextureEditor
    pos, uv, faces = read_obj(os.path.join(folder, name + ".obj"))
    pic = np.asarray(Image.open(os.path.join(folder, name + ".png")).convert("RGB"))
    root = tk.Tk()
    root.withdraw()
    theme.apply(root)
    host = Host(root, folder, name)
    ed = TextureEditor(host, {"picture": pic, "pos": pos, "uv": uv, "faces": faces, "facing": "-y"})
    ed.protocol("WM_DELETE_WINDOW", root.destroy)
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
