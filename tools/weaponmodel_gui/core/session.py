"""A headless editor session for the weapon tool: the same code the window runs (donors, fit, placement, hands, build, check, save),
driven by calls instead of the mouse, with pictures drawn by the same renderer. The MCP server (core/mcp.py) is a thin skin on this.

ASCII only. Nothing here prints to stdout.
"""
from __future__ import annotations

import io
import os

import numpy as np
from PIL import Image, ImageDraw

from . import export, handpose as H
from . import job as J
from . import render as R
from .donor import Donor, best_player_sequence
from .mdl_read import Mdl
from .weapon import Placement, Weapon

VARIANTS = "vpw"


def _floats(v, n, what):
    if v is None:
        return None
    if isinstance(v, str):
        v = [x for x in v.replace(",", " ").split()]
    v = [float(x) for x in v]
    if len(v) != n:
        raise ValueError("%s needs %d numbers" % (what, n))
    return tuple(v)


class Session:
    def __init__(self, work: str, library: list | None = None, game: str | None = None, hd_player: str | None = None):
        self.work = os.path.abspath(work)
        self.library = [d for d in (library or []) if d]
        self.game = game
        self.weapon: Weapon | None = None
        self.wview = None
        self.family = ""
        self.donor_paths: dict = {}
        self.donors: dict = {}
        self.dviews: dict = {}
        self.fits: dict = {}
        self.pl = {k: Placement() for k in VARIANTS}
        self.assign = {k: {} for k in VARIANTS}
        self.hands: dict = {}                 # the saved form, see core/handpose.from_named
        self.hand_base = None
        self.results: dict = {}
        self.checks: dict = {}
        self.name = "weapon"
        self.player_path = hd_player or os.path.join(J.model_dir(), "players", "gordon.mdl")
        self.player: Mdl | None = None
        self.pview = None
        self.p_ref = (0, 0.0)
        self.log_lines: list = []

    # ---- donors -----------------------------------------------------------------------------------------------------------
    def families(self) -> dict:
        return J.all_families(None, self.library)

    def donor_list(self, match: str = "") -> list:
        out = []
        for fam, files in sorted(self.families().items()):
            if match and match.lower() not in fam.lower():
                continue
            row = {"family": fam, "has": "".join(k for k in VARIANTS if k in files)}
            if "v" in files:
                try:
                    m = Mdl.load(files["v"])
                    row["v_animations"] = [s["label"] for s in m.sequences]
                except Exception as e:  # noqa: BLE001
                    row["v_animations"] = "unreadable: %s" % e
            out.append(row)
        return out

    def donor_info(self, family: str, variant: str = "v") -> dict:
        files = self.families().get(family)
        if not files or variant not in files:
            raise ValueError("no %s_ donor in the family %r (donors: use the donors tool)" % (variant, family))
        d = Donor(files[variant])
        c, barrel, up, side, length, muzzle = d.weapon_frame()
        info = {"family": family, "variant": variant, "file": files[variant], "kind": d.kind, "weapon_bone": d.bones[d.weapon_bone][0],
                "weapon_length": round(length, 1), "bones": len(d.bones), "triangles_of_the_donor_weapon": None,
                "animations": [{"index": i, "name": s["label"], "frames": s["numframes"], "fps": s["fps"]} for i, s in enumerate(d.mdl.sequences)]}
        if d.kind == "v":
            info["arm_and_finger_bones"] = [d.bones[b][0] for b in range(len(d.bones)) if b not in d.weapon_bones]
            info["grip_point"] = np.round(d.grip_point(), 1).tolist()
        info["muzzle"] = np.round(muzzle, 1).tolist()
        info.pop("triangles_of_the_donor_weapon")
        return info

    # ---- loading ----------------------------------------------------------------------------------------------------------
    def load(self, weapon: str, family: str | None = None, texture: str | None = None, name: str | None = None,
             donors: dict | None = None, player: str | None = None) -> dict:
        path = weapon
        if not os.path.isfile(path):
            fam = self.families()
            lab = weapon.lower()
            hit = None
            for f, files in fam.items():
                for k, p in files.items():
                    if lab in ("%s_%s" % (k, f)).lower() and lab == ("%s_%s" % (k, f)).lower():
                        hit = p
            if hit is None:
                raise ValueError("no such file %r (a stock weapon is given as v_ak47, p_mk23 ...)" % weapon)
            path = hit
        self.name = "".join(ch for ch in (name or os.path.splitext(os.path.basename(path))[0]).lower() if ch.isalnum() or ch in "_-")[:24] or "weapon"
        self.weapon = Weapon(path, texture, self.name)
        from ui.preview import WeaponView
        self.wview = WeaponView(self.weapon)
        self.results, self.checks = {}, {}
        if player:
            self.player_path = player
        self._load_player()
        if family or donors:
            self.set_donor(family, donors)
        w = self.weapon
        return {"name": self.name, "triangles": int(len(w.src.faces)), "vertices": int(len(w.src.pos)), "length": round(float(w.length), 1),
                "notes": list(w.notes), "family": self.family, "donors": {k: os.path.basename(v) for k, v in self.donor_paths.items()}}

    def _load_player(self):
        from ui.preview import PlayerView
        if os.path.isfile(self.player_path):
            self.player = Mdl.load(self.player_path)
            self.pview = PlayerView(self.player)

    def set_donor(self, family: str | None = None, donors: dict | None = None) -> dict:
        from ui.preview import DonorView
        paths = {}
        if family:
            files = self.families().get(family)
            if not files:
                raise ValueError("no donor family %r (donors tool lists them)" % family)
            paths = dict(files)
            self.family = family
        for k, p in (donors or {}).items():
            if k in VARIANTS and p:
                paths[k] = p
        if not paths:
            raise ValueError("give a family or donor paths")
        self.donor_paths, self.donors, self.dviews, self.fits = paths, {}, {}, {}
        for k in VARIANTS:
            if k in paths and os.path.isfile(paths[k]):
                d = Donor(paths[k])
                self.donors[k] = d
                self.dviews[k] = DonorView(d)
        self.hands = {}
        self.hand_base = self.donors["v"].mdl if "v" in self.donors else None
        d = self.donors.get("p")
        if d is not None and self.player is not None:
            self.p_ref = (best_player_sequence(self.player, d), 0.0)
            d.attach_player(self.player, self.p_ref[0], self.p_ref[1])
        if self.weapon is not None:
            for k, dd in self.donors.items():
                self.fits[k] = self.weapon.fit(dd)
        self.pl = {k: Placement() for k in VARIANTS}
        self.results, self.checks = {}, {}
        return {"family": self.family, "donors": {k: os.path.basename(v) for k, v in self.donor_paths.items()}}

    def _need(self, k=None):
        if self.weapon is None:
            raise ValueError("load a weapon first (the load tool)")
        if not self.donors:
            raise ValueError("pick a donor first (the donor tool or load with family)")
        if k is not None and k not in self.donors:
            raise ValueError("this donor has no %s_ model" % k)

    # ---- placement --------------------------------------------------------------------------------------------------------
    def place(self, variant: str, off=None, rot=None, scale=None, flip_barrel=None, flip_up=None, roll=None, grip=None, auto_fit=False,
              add: bool = False) -> dict:
        self._need(variant)
        p = Placement() if auto_fit else self.pl[variant]
        off, rot = _floats(off, 3, "off"), _floats(rot, 3, "rot")
        if off is not None:
            p.off = tuple(a + b for a, b in zip(p.off, off)) if add else off
        if rot is not None:
            p.rot = tuple(a + b for a, b in zip(p.rot, rot)) if add else rot
        if scale is not None:
            p.scale = p.scale * float(scale) if add else float(scale)
        if flip_barrel is not None:
            p.flip_barrel = bool(flip_barrel)
        if flip_up is not None:
            p.flip_up = bool(flip_up)
        if roll is not None:
            p.roll = int(roll) % 4
        self.pl[variant] = p
        note = ""
        if grip:
            note = self._grip(variant, grip)
        self.results.pop(variant, None)
        return {"variant": variant, "off": [round(x, 2) for x in p.off], "rot": [round(x, 2) for x in p.rot], "scale": round(p.scale, 4),
                "flip_barrel": p.flip_barrel, "flip_up": p.flip_up, "roll": p.roll, "grip": note}

    def _grip(self, k, grip) -> str:
        """grip = {"along": 0..1, "height": 0..1}: the part of the weapon the hand holds, as a fraction from its rear to its muzzle end and
        from its bottom to its top. That spot is moved onto the donor's hand. (A whole number list [x, y, z] is a point in donor space.)"""
        d = self.donors[k]
        fit, p = self.fits[k], self.pl[k]
        P = self.wview.bounds(fit, p)
        target = d.grip_point()
        if isinstance(grip, (list, tuple)):
            spot = np.asarray(grip, dtype=np.float64)
            i = int(np.argmin(np.linalg.norm(P - spot, axis=1)))
        else:
            a = float(grip.get("along", 0.3))
            h = float(grip.get("height", 0.15))
            c = P.mean(axis=0)
            t = (P - c) @ fit.barrel_d
            u = (P - c) @ fit.up_d
            tn = (t - t.min()) / max(1e-9, t.max() - t.min())
            un = (u - u.min()) / max(1e-9, u.max() - u.min())
            i = int(np.argmin((tn - a) ** 2 + (un - h) ** 2))
        p.off = tuple(float(x + y) for x, y in zip(p.off, target - P[i]))
        return "the spot at along %s height %s of your weapon is now in the hand" % (grip.get("along", "-") if isinstance(grip, dict) else "-",
                                                                                      grip.get("height", "-") if isinstance(grip, dict) else "-")

    def set_hands(self, edit: dict | None = None, clear: bool = False) -> dict:
        """edit is the saved form: {"all": {bone: [x,y,z,rx,ry,rz]}, "animations": {name: {bone: [...]}}, "keys": {name: {frame: {bone: [...]}}}}
        (angles in degrees). Merged into the pose already set; clear removes it all."""
        self._need("v")
        if clear:
            self.hands = {}
        if edit:
            merged = {"all": dict(self.hands.get("all", {})), "animations": {k: dict(v) for k, v in self.hands.get("animations", {}).items()},
                      "keys": {k: {f: dict(b) for f, b in v.items()} for k, v in self.hands.get("keys", {}).items()}}
            if not any(k in edit for k in ("all", "animations", "keys")):
                edit = {"all": edit}
            merged["all"].update(edit.get("all") or {})
            for n, d in (edit.get("animations") or {}).items():
                merged["animations"].setdefault(n, {}).update(d)
            for n, fr in (edit.get("keys") or {}).items():
                for f, d in fr.items():
                    merged["keys"].setdefault(n, {}).setdefault(str(f), {}).update(d)
            H.from_named(self.hand_base, merged)               # raises on an unknown bone or animation
            self.hands = {k: v for k, v in merged.items() if v}
        e = H.from_named(self.hand_base, self.hands)
        self.donors["v"].mdl = self.hand_base.with_hand(e) if not e.empty() else self.hand_base
        self.results.pop("v", None)
        return {"hands": self.hands}

    # ---- pictures ---------------------------------------------------------------------------------------------------------
    def _seq(self, k, seq) -> int:
        m = self.player if (k == "p" and self.player is not None) else self.donors[k].mdl
        if seq is None:
            return self.p_ref[0] if (k == "p" and self.player is not None) else 0
        if isinstance(seq, str) and not seq.lstrip("-").isdigit():
            for i, s in enumerate(m.sequences):
                if s["label"] == seq:
                    return i
            raise ValueError("no animation %r (names: %s)" % (seq, ", ".join(s["label"] for s in m.sequences)))
        i = int(seq)
        if not 0 <= i < len(m.sequences):
            raise ValueError("animation %d does not exist (0..%d)" % (i, len(m.sequences) - 1))
        return i

    def _poses(self, k, seq, fr):
        from ui.preview import mapped_pose
        d = self.donors[k]
        if k == "p" and self.player is not None:
            return mapped_pose(d.mdl, self.player, self.player.pose(seq, fr)), d.rest(), self.player.pose(seq, fr)
        now = d.world(seq, fr)
        return now, d.rest(), now

    def _scene(self, k, seq, fr, ghost=True, bones=False, select=None):
        d, dv = self.donors[k], self.dviews[k]
        now, rest, carrier = self._poses(k, seq, fr)
        layers, textures = [], []
        if k == "p" and self.pview is not None:
            layers.append(self.pview.layer(carrier))
            textures = list(self.pview.textures)
        else:
            ly = dv.layer(now, False)
            if ly is not None:
                layers.append(ly)
            textures = list(dv.textures)
        lines, pts = [], []
        if self.weapon is not None and k in self.fits:
            wl, _ = self.wview.layers(self.fits[k], self.pl[k], d, now, rest, self.assign[k], None)
            base = len(textures)
            textures.append(self.wview.tex)
            for ly in wl:
                if ly.tex is not None:
                    ly.tex = ly.tex + base
            layers += wl
            m0 = self.weapon.muzzle_world(self.fits[k], self.pl[k])
            from ui.preview import carry
            mw = carry(now, rest, d.weapon_bone, m0)
            pts = [mw]
            lines = [(mw, mw + self.fits[k].barrel_d * 4.0)]
        if ghost:
            g = dv.layer(now, True, 0.0)
            if g is not None:
                g.alpha = 0.45
                g.vcol = np.broadcast_to(np.array([120, 200, 255.0]), g.pos.shape).copy()
                layers.insert(0, g)
        if bones and k == "v":
            keep = [b for b in range(len(d.bones)) if b not in d.weapon_bones]
            ks = set(keep)
            lines += [(now[d.bones[b][1]][:, 3], now[b][:, 3]) for b in keep if d.bones[b][1] in ks]
        return layers, textures, lines, pts, now

    def render(self, variant: str = "v", view: str = "place", animation=None, frame: float = 0.0, yaw: float = 20.0, pitch: float = 10.0,
               zoom: float = 1.0, size: tuple = (640, 400), mode: str = "tex", wire: bool = False, ghost: bool = True,
               bones: bool = False, focus: str = "weapon") -> bytes:
        self._need(variant)
        k = variant
        seq = self._seq(k, animation)
        fr = float(frame)
        if view == "result":
            if k not in self.results:
                self.build([k])
            r = self.results[k]
            m = Mdl(r.data)
            g = m.geometry()
            if k == "p" and self.player is not None:
                from ui.preview import mapped_pose
                pose = mapped_pose(m, self.player, self.player.pose(seq, fr))
                ly = R.to_layer(m, g, pose)
                layers = [self.pview.layer(self.player.pose(seq, fr)), ly]
                ly.tex = ly.tex + len(self.pview.textures)
                textures = list(self.pview.textures) + [t.rgb() for t in m.textures]
            else:
                pose = m.pose(seq if seq < len(m.sequences) else 0, fr)
                layers = [R.to_layer(m, g, pose)]
                textures = [t.rgb() for t in m.textures]
            lines, pts = [], []
        else:
            layers, textures, lines, pts, now = self._scene(k, seq, fr, ghost, bones)
        if focus == "all":
            pos = np.concatenate([ly.pos.reshape(-1, 3) for ly in layers])
        elif self.weapon is not None and k in self.fits and view != "result":
            pos = self.wview.bounds(self.fits[k], self.pl[k])
            d = self.donors[k]
            gp = d.weapon_points()
            pos = np.concatenate([pos, gp[0][np.unique(gp[1])]])
        else:
            pos = np.concatenate([ly.pos.reshape(-1, 3) for ly in layers])
        w, h = int(size[0]), int(size[1])
        cam = R.fit_camera(pos, float(yaw), float(pitch), 30.0, margin=1.15 if focus == "weapon" else 1.05)
        cam.dist = cam.dist / max(0.1, float(zoom))
        img = R.render(layers, cam, w, h, textures, {"tex": "tex", "flat": "flat", "normal": "normal"}.get(mode, "tex"), bool(wire))
        if lines:
            img = R.draw_lines(img, cam, lines, (92, 255, 168))
        if pts:
            img = R.draw_points(img, cam, pts)
        im = Image.fromarray(img)
        names = (self.player if (k == "p" and self.player is not None) else self.donors[k].mdl).sequences
        ImageDraw.Draw(im).text((8, 6), "%s_%s %s  %s  frame %d  yaw %d pitch %d" % (k, self.name, view, names[seq]["label"], int(fr), yaw, pitch),
                                fill=(255, 83, 20))
        buf = io.BytesIO()
        im.save(buf, "PNG")
        return buf.getvalue()

    def sheet(self, variant: str = "v", view: str = "place", animation=None, frame: float = 0.0, size: int = 360, **kw) -> bytes:
        """Four views of the same pose side by side: the three-quarter, side, top and front."""
        tiles = []
        for yaw, pitch in ((25, 12), (90, 0), (0, 80), (0, 0)):
            tiles.append(Image.open(io.BytesIO(self.render(variant, view, animation, frame, yaw, pitch, size=(size, int(size * 0.75)), **kw))))
        w, h = tiles[0].size
        out = Image.new("RGB", (w * 2, h * 2))
        for i, t in enumerate(tiles):
            out.paste(t, ((i % 2) * w, (i // 2) * h))
        buf = io.BytesIO()
        out.save(buf, "PNG")
        return buf.getvalue()

    # ---- build, check, save -----------------------------------------------------------------------------------------------
    def make_job(self, variants: str = "vpw", tris: dict | None = None, texsize: dict | None = None) -> J.Job:
        self._need()
        vs = "".join(k for k in variants if k in self.donors)
        if not vs:
            raise ValueError("none of %r exists in this donor" % variants)
        job = J.Job(self.weapon.path, self.name, None, {k: self.donor_paths[k] for k in vs}, {k: self.pl[k].copy() for k in vs}, vs,
                    dict(tris or {}), dict(texsize or {}), False, 1.0, {k: dict(self.assign[k]) for k in vs}, {}, self.family)
        job.hands = self.hands or None
        job.player = self.player_path if "p" in vs else None
        job.player_pose = tuple(self.p_ref) if "p" in vs else None
        return job

    def build(self, variants: str = "vpw") -> dict:
        job = self.make_job(variants)
        res, chk, _ = J.run(job, log=self.log_lines.append, weapon=self.weapon)
        self.results.update(res)
        self.checks.update(chk)
        out = {}
        for k in res:
            r = res[k]
            out[k] = {"verdict": J.verify.verdict(chk[k]), "bytes": r.stats["bytes"], "triangles": r.stats["tris"], "vertices": r.stats["verts"],
                      "picture": "%dx%d" % tuple(r.stats["texture"]),
                      "problems": [("%s: %s" % (lv, t)) for lv, t in chk[k] if lv in ("warn", "fail")]}
        return out

    def save(self, variants: str = "vpw", install: bool = False) -> dict:
        job = self.make_job(variants)
        res, chk, w = J.run(job, log=self.log_lines.append, weapon=self.weapon)
        opts = {"tris": job.targets, "texsize": job.texsizes, "player": job.player,
                "player_pose": list(job.player_pose) if job.player_pose else None, "hands": job.hands}
        paths = export.save_all(res, self.work, self.name, self.weapon.path, self.family, job.donors, job.placements, w.src.name, options=opts,
                                log=self.log_lines.append)
        out = {"saved": paths, "verdicts": {k: J.verify.verdict(c) for k, c in chk.items()}}
        if install:
            if not self.game:
                raise ValueError("the server was started without --game, so it may not install into the game")
            out["installed"] = export.install(paths, self.game, "h9", log=self.log_lines.append)
        return out
