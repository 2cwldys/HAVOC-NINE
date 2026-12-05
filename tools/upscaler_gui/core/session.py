"""The upscaler without a window: collect textures (pictures, folders, maps, WADs, lists, skybox sets), upscale them, look at a
before and after, write them. The command line (core/cli.py) and the MCP server (core/mcp.py) are both thin skins on this, and use the same
code the window uses (engine/runner.py, core/goldsrc.py, core/skybox.py, core/images.py).

ASCII only. Nothing here prints to stdout.
"""
from __future__ import annotations

import fnmatch
import io
import time
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from core import goldsrc as gs
from core import images as im
from core import skybox as sk

DEFAULT_LIMIT = 6.5          # the drift a sky face may reach before it is mixed back toward Lanczos (the window's default)


class Item:
    __slots__ = ("id", "name", "path", "rgba", "key", "dests", "sky", "out", "drift", "blend", "state", "source")

    def __init__(self, name, path, rgba, key, dests=None, sky=None, source=""):
        self.id = 0
        self.name, self.path, self.rgba, self.key = name, Path(path), rgba, key
        self.dests = list(dests or [])
        self.sky = sky                    # (SkySet, suffix) for a sky face
        self.out = None
        self.drift = None
        self.blend = None
        self.state = "waiting"
        self.source = source

    @property
    def size(self):
        return "%dx%d" % (self.rgba.shape[1], self.rgba.shape[0])

    def base(self) -> str:
        return self.path.stem if self.path.suffix.lower() in im.IMAGE_SUFFIXES else self.path.name


class Session:
    def __init__(self, model: str, tile: int = 256, game: str | None = None, log=None):
        self.model = Path(model)
        self.tile = int(tile)
        self.game = Path(game) if game else None
        self.log = log or (lambda m: None)
        self.items: list[Item] = []
        self.by_key: dict = {}
        self.skies: dict = {}             # set name -> {suffix: Item}
        self._up = None

    # ---- the model --------------------------------------------------------------------------------------------------------
    def engine(self):
        if not self.model.is_file():
            raise ValueError("no model at %s (README.txt says how to make it)" % self.model)
        from engine.runner import Upscaler
        if self._up is None or self._up.tile != self.tile:
            self.log("loading the model")
            self._up = Upscaler(self.model, tile=self.tile)
            self._up.probe()
        return self._up

    def provider(self) -> str:
        return "%s x%d" % (self._up.provider, self._up.scale) if self._up else "not loaded yet"

    # ---- collecting -------------------------------------------------------------------------------------------------------
    def _register(self, it: Item):
        it.id = len(self.items) + 1
        self.items.append(it)
        self.by_key[it.key] = it

    def add(self, paths, per_map: bool = True, recursive: bool = False) -> dict:
        """Pictures, folders of pictures, maps (.bsp), a map's .res, WADs and texture lists (.txt, .lst)."""
        added = merged = skipped = 0
        notes: list = []
        loader = None
        for raw in paths:
            p = Path(raw)
            if not p.exists():
                notes.append("%s: no such file" % raw)
                continue
            files = [p]
            if p.is_dir():
                it = p.rglob("*") if recursive else p.glob("*")
                files = sorted(f for f in it if f.suffix.lower() in im.IMAGE_SUFFIXES)
                if not files:
                    notes.append("%s: no pictures in it%s" % (raw, "" if recursive else " (recursive adds the folders below)"))
            for f in files:
                if f.suffix.lower() in im.IMAGE_SUFFIXES:
                    try:
                        rgba = im.load_rgba(f)
                    except Exception:
                        skipped += 1
                        continue
                    key = im.pixel_key(rgba)
                    if key in self.by_key:
                        skipped += 1
                        continue
                    self._register(Item(f.name, f, rgba, key, source=str(f)))
                    added += 1
                    continue
                if loader is None:
                    mod = self.game or gs.game_folder_of(f)
                    if mod and self.game is None:
                        self.game = mod
                    loader = gs.Loader(mod, per_map=per_map)
                try:
                    textures = loader.load(f)
                except Exception as e:  # noqa: BLE001
                    notes.append("%s: %s" % (f.name, e))
                    continue
                for tex in textures:
                    key = im.pixel_key(tex.rgba)
                    old = self.by_key.get(key)
                    if old is not None:
                        for d in tex.dest:
                            if d not in old.dests:
                                old.dests.append(d)
                        merged += 1
                        continue
                    self._register(Item(tex.name, Path(tex.name), tex.rgba, key, tex.dest, source=tex.source))
                    added += 1
        if loader is not None:
            notes += loader.notes
        return {"added": added, "already_in_the_list": merged, "skipped": skipped, "notes": notes, "total": len(self.items)}

    def add_sky(self, folder: str) -> dict:
        """Every complete skybox set (rt bk lf ft up dn) in a folder, as sets."""
        d = Path(folder)
        if not d.is_dir():
            raise ValueError("%s is not a folder" % folder)
        sets, partial = sk.find_sets(sorted(p for p in d.rglob("*") if p.suffix.lower() in sk.PICTURE_SUFFIXES))
        added, bad = [], []
        for s in sets:
            name = s.stem.lower()
            if name in self.skies:
                continue
            try:
                faces = {suf: im.load_rgba(s.paths[suf]) for suf in sk.SUFFIXES}
            except Exception:
                bad.append(s.stem)
                continue
            if len({f.shape for f in faces.values()}) != 1 or faces["rt"].shape[0] != faces["rt"].shape[1]:
                bad.append(s.stem)
                continue
            members = {}
            for suf in sk.SUFFIXES:
                it = Item(s.out_name(suf), s.paths[suf], faces[suf], "sky:%s:%s:%s" % (name, suf, im.pixel_key(faces[suf])),
                          sky=(s, suf), source=str(s.paths[suf]))
                self._register(it)
                members[suf] = it
            self.skies[name] = members
            added.append(s.stem)
        return {"sets": added, "incomplete": [p.stem for p in partial], "unreadable_or_not_square": bad}

    # ---- choosing ---------------------------------------------------------------------------------------------------------
    def select(self, what=None, limit: int | None = None) -> list:
        """What is a list of: 'all', an id, a name or a glob like 'wall*', a sky set name. Nothing means all. A sky face stands for its set."""
        if what is None or what == "all" or what == ["all"] or what == []:
            chosen = list(self.items)
        else:
            if isinstance(what, (str, int)):
                what = [what]
            chosen = []
            for w in what:
                w = str(w).strip()
                if w.isdigit():
                    chosen += [i for i in self.items if i.id == int(w)]
                elif w.lower() in self.skies:
                    chosen += list(self.skies[w.lower()].values())
                else:
                    pat = w.lower() if any(c in w for c in "*?[") else "*" + w.lower() + "*"
                    chosen += [i for i in self.items if fnmatch.fnmatch(i.name.lower(), pat)]
            if not chosen:
                raise ValueError("nothing in the list matches %s (the list tool shows what there is)" % what)
        seen, out = set(), []
        for i in chosen:
            if i.id not in seen:
                seen.add(i.id)
                out.append(i)
        return out[:limit] if limit else out

    def rows(self, match=None, limit: int = 200) -> list:
        sel = self.select(match) if match else self.items
        return [{"id": i.id, "name": i.name, "size": i.size, "state": i.state, "drift": None if i.drift is None else round(float(i.drift), 2),
                 "source": i.source if not i.sky else "sky set " + i.sky[0].stem, "goes_to": i.dests} for i in sel[:limit]]

    # ---- upscaling --------------------------------------------------------------------------------------------------------
    def upscale(self, what=None, fidelity: float = 1.0, scale: int = 4, max_drift: float = DEFAULT_LIMIT, limit: int | None = None,
                progress=None, cancel=None) -> dict:
        """Upscales the chosen items (a sky set as a set). fidelity 1 = the model alone, 0 = Lanczos."""
        if not 0.0 <= float(fidelity) <= 1.0:
            raise ValueError("fidelity is 0..1")
        if int(scale) not in (2, 3, 4):
            raise ValueError("scale is 2, 3 or 4")
        from engine.runner import faithfulness
        up = self.engine()
        sel = self.select(what, limit)
        plain = [i for i in sel if not i.sky]
        sets = sorted({i.sky[0].stem.lower() for i in sel if i.sky})
        t0 = time.time()
        done, worst = 0, None
        total = len(plain) + len(sets)
        for it in plain:
            if cancel and cancel():
                break
            it.out = up.upscale(it.rgba, blend=float(fidelity), out_scale=int(scale))
            it.drift = faithfulness(it.rgba, it.out)
            it.state = "done"
            done += 1
            if worst is None or it.drift > worst[1]:
                worst = (it.name, it.drift)
            if progress:
                progress(done, total, it.name)
        sky_notes = []
        for name in sets:
            if cancel and cancel():
                break
            members = self.skies[name]
            faces = {suf: it.rgba[:, :, :3] for suf, it in members.items()}
            res = sk.upscale_set(faces, lambda rgb: up._tiled(rgb), model_scale=up.probe(), blend=float(fidelity), out_scale=int(scale),
                                 max_drift=(float(max_drift) or None))
            for suf, it in members.items():
                f = res.faces[suf]
                it.out = np.dstack([f, np.full(f.shape[:2], 255, dtype=np.uint8)])
                it.drift, it.blend, it.state = res.drifts[suf], res.blends[suf], "done"
            sky_notes.append("%s: sides %s %s, model share %s" % (name, "-".join(res.ring), "joined" if res.ring_joined else "NOT joined (done one at a time)",
                                                                   "%.2f" % min(res.blends.values())))
            done += 1
            if progress:
                progress(done, total, "sky " + name)
        return {"done": done, "of": total, "seconds": round(time.time() - t0, 1), "provider": self.provider(), "sky": sky_notes,
                "most_changed": None if worst is None else {"name": worst[0], "drift": round(float(worst[1]), 2)},
                "note": "drift: how far the result moved from the source when shrunk back; Lanczos is about 2, above ~8 the model is inventing"}

    # ---- looking ----------------------------------------------------------------------------------------------------------
    def compare(self, what, crop: int = 96, x: int | None = None, y: int | None = None, zoom: int | None = None) -> bytes:
        """One picture: the source, a plain Lanczos enlargement and the model's result, the same patch of each, at 1:1 pixels of the result.
        The item must have been upscaled."""
        it = self.select(what)[0]
        if it.out is None:
            raise ValueError("%s is not upscaled yet (the upscale tool)" % it.name)
        h, w = it.rgba.shape[:2]
        s = max(1, it.out.shape[1] // w)
        c = max(8, min(int(crop), w, h))
        x0 = max(0, min(w - c, (w - c) // 2 if x is None else int(x)))
        y0 = max(0, min(h - c, (h - c) // 2 if y is None else int(y)))
        z = max(1, int(zoom)) if zoom else max(1, 384 // (c * s))      # by default each panel is about 384 pixels
        patch = it.rgba[y0:y0 + c, x0:x0 + c]
        size = (c * s * z, c * s * z)
        panels = [("SOURCE", Image.fromarray(patch).resize(size, Image.NEAREST)),
                  ("LANCZOS", Image.fromarray(patch).resize(size, Image.LANCZOS)),
                  ("MODEL%s" % ("" if it.blend is None else " (sky share %.2f)" % it.blend),
                   Image.fromarray(it.out[y0 * s:(y0 + c) * s, x0 * s:(x0 + c) * s]).resize(size, Image.NEAREST if z > 1 else Image.LANCZOS))]
        pw, ph = size
        out = Image.new("RGB", (pw * 3 + 8, ph + 22), (21, 7, 27))
        for k, (label, p) in enumerate(panels):
            bg = Image.new("RGBA", p.size, (40, 30, 48, 255))
            bg.alpha_composite(p.convert("RGBA"))
            out.paste(bg.convert("RGB"), (k * (pw + 4), 22))
            ImageDraw.Draw(out).text((k * (pw + 4) + 4, 5), label, fill=(255, 83, 20))
        buf = io.BytesIO()
        out.save(buf, "PNG")
        return buf.getvalue()

    # ---- writing ----------------------------------------------------------------------------------------------------------
    def save(self, what=None, out: str | None = None, into_game: str | None = None, fmt: str = "png") -> dict:
        """Writes upscaled items: to a folder (out), or where the engine reads them (<mod>/materials/..., into_game)."""
        if fmt not in ("png", "tga"):
            raise ValueError("format is png or tga")
        if bool(out) == bool(into_game):
            raise ValueError("give one of out (a folder) or into_game (the mod folder, ts)")
        sel = [i for i in self.select(what) if i.out is not None]
        if not sel:
            raise ValueError("nothing upscaled to save (the upscale tool)")
        written, used = [], set()
        if into_game:
            mod = Path(into_game)
            root = (mod.parent if mod.name.lower() == "materials" else mod) / "materials"
        for it in sel:
            if it.sky:
                target = (Path(out) if out else root / "gfx" / "env") / it.name
                sk.save_tga_rgb(target, it.out[:, :, :3])
                written.append(str(target))
                continue
            places = [Path(out) / self._unique(it, used)] if out else [root / (d) for d in (it.dests or ["common/" + it.base()])]
            for t in places:
                t = t.with_name(t.name + "." + fmt)
                (im.save_png if fmt == "png" else im.save_tga)(t, it.out)
                written.append(str(t))
        return {"written": len(written), "to": str(out or root), "files": written[:20] + (["..."] if len(written) > 20 else []),
                "note": None if not into_game else "the game reads them with host_allow_materials 2"}

    @staticmethod
    def _unique(it, used) -> str:
        n = gs.safe_name(it.base())
        if n.lower() in used:
            n = "%s_%s" % (n, it.key[:6])
        used.add(n.lower())
        return n
