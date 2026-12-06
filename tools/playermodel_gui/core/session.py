"""A headless editor session for the playermodel tool: the same pipeline the window runs (load, make, refit, check, save), driven by calls,
with the pictures drawn by the window's own scene builders and the same renderer. The MCP server (core/mcp.py) is a thin skin on this.

ASCII only. Nothing here prints to stdout.
"""
from __future__ import annotations

import io
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from core import build as B
from core import decimate as D
from core import export as X
from core import render as R
from core import skin as S
from core import stance as ST
from core import verify as V
from core.mdl_read import Mdl


class _Var:
    """Stands in for a tk variable in the window's scene builders."""

    def __init__(self, v):
        self.v = v

    def get(self):
        return self.v

    def set(self, v):
        self.v = v


def _scenes_class():
    """The window's own scene builders on a plain object: they only read the attributes Session sets on it."""
    from ui.app import App

    class Scenes:
        pass

    for n in ("scene_donor", "scene_input", "scene_aligned", "scene_skin", "scene_result", "stand_range", "skeleton_lines",
              "hitbox_lines", "mode", "seq_index", "add_sharp"):
        setattr(Scenes, n, getattr(App, n))
    return Scenes


def bundled_donor():
    from ui.app import bundled_donor as bd
    return bd()


FIT_NAMES = ("z_apex", "clav_z", "head_z", "crotch_z", "hip_cone_deg", "ankle_mix", "ankle_off", "arm_turn")


class Session:
    def __init__(self, work: str, game: str | None = None):
        self.work = os.path.abspath(work)
        self.game = game
        s = self.sc = _scenes_class()()
        s.v_wire, s.v_skel, s.v_hit, s.v_ghost, s.v_stretch = _Var(False), _Var(False), _Var(False), _Var(True), _Var(False)
        s.v_bone, s.v_frame, s.v_seq, s.v_mode = _Var("(all)"), _Var(0.0), _Var("1"), _Var("Textured")
        s.v_sharp, s.v_crease_deg = _Var(False), _Var("55")
        s.stage = B.Stage()
        s.res = s.res_geom = s.res_tex = s.src_preview = None
        self.log_lines: list = []
        self.name = "player"
        self.model = self.texture = None
        self.opt = B.Options()
        self.stance = None
        self.donor_label = ""
        self.set_donor(None)

    def log(self, m):
        self.log_lines.append(str(m))

    # ---- donor ------------------------------------------------------------------------------------------------------------
    def set_donor(self, path: str | None = None, stance: str | None = None, scope: str = "body", which: str = "idle") -> dict:
        s = self.sc
        p = path or (str(bundled_donor()) if bundled_donor() else None)
        if not p or not os.path.isfile(p):
            raise ValueError("no donor file %r (the bundled gordon.mdl is missing: pass a path)" % (path or ""))
        d = B.load_donor(p)
        self.donor_label, self.stance = os.path.basename(p), None
        if stance:
            if not os.path.isfile(stance):
                raise ValueError("no stance model %r" % stance)
            d = ST.borrow(d, stance, ST.parse_which(which), scope, self.log)
            self.stance = {"from": os.path.basename(stance), "scope": scope, "which": which}
        s.donor, s.donor_geom = d, d.geometry()
        s.donor_tex = [t.rgb() for t in d.textures]
        s.stage = B.Stage()
        s.res = s.res_geom = s.res_tex = s.src_preview = None
        s.v_seq.set("1" if len(d.sequences) > 1 else "0")
        return self.donor_info()

    def donor_info(self) -> dict:
        d = self.sc.donor
        return {"donor": self.donor_label, "stance": self.stance, "bones": d.nbones,
                "animations": [{"index": i, "name": x["label"], "frames": x["numframes"], "fps": x["fps"]}
                               for i, x in enumerate(d.sequences)]}

    # ---- load, make, refit ------------------------------------------------------------------------------------------------
    def load(self, model: str, texture: str | None = None, name: str | None = None) -> dict:
        s = self.sc
        if not os.path.isfile(model):
            raise ValueError("no such file %r" % model)
        if texture and not os.path.isfile(texture):
            raise ValueError("no such picture %r" % texture)
        self.name = "".join(c for c in (name or Path(model).stem).lower() if c.isalnum() or c in "_-")[:24] or "player"
        st = B.Stage()
        B.stage_load(st, model, s.donor, texture, self.log)
        sm = st.src
        p, u, f = D.quick_reduce(sm.pos, sm.uv, sm.faces, 14000)
        s.stage, s.src_preview = st, (p, u, f, np.asarray(sm.texture))
        s.res = s.res_geom = s.res_tex = None
        self.model, self.texture = model, texture
        return {"name": self.name, "triangles": int(sm.tri_count), "vertices": int(len(sm.pos)), "notes": list(sm.notes or [])}

    def _fit_values(self, params) -> dict:
        out = {}
        for k, v in (params or {}).items():
            if k not in S.SkinParams.__dataclass_fields__:
                raise ValueError("unknown fit value %r; known: %s" % (k, ", ".join(S.SkinParams.__dataclass_fields__)))
            out[k] = type(getattr(S.SkinParams(), k))(float(v))
        return out

    def _adopt(self):
        s = self.sc
        s.res = Mdl(s.stage.mdl_bytes)
        s.res_geom = s.res.geometry()
        s.res_tex = [t.rgb() for t in s.res.textures]

    def make(self, triangles: int = 3600, picture: int = 512, dither: bool = False, turn: int | None = None, scale: float = 1.0,
             params: dict | None = None, warp: bool = True) -> dict:
        s = self.sc
        if self.model is None:
            raise ValueError("load a model first (the load tool)")
        self.opt = B.Options(name=self.name, target_tris=int(triangles), texture_size=int(picture), dither=bool(dither),
                             turn=(int(turn) or None) if turn is not None else None, scale_mul=float(scale), warp=bool(warp),
                             params=self._fit_values(params))
        st = B.Stage()
        B.make(self.model, s.donor, self.opt, self.texture, self.log, st)
        sm = st.src
        p, u, f = D.quick_reduce(sm.pos, sm.uv, sm.faces, 14000)
        s.stage, s.src_preview = st, (p, u, f, np.asarray(sm.texture))
        self._adopt()
        return self._summary()

    def refit(self, params: dict | None = None, scale: float | None = None, turn: int | None = None) -> dict:
        """Changes the fit (armpit height and the rest, scale, turn) without decimating again."""
        st = self.sc.stage
        if st.dec is None:
            raise ValueError("make the model first")
        o = self.opt
        o.params.update(self._fit_values(params))
        if scale is not None:
            o.scale_mul = float(scale)
        if turn is not None:
            o.turn = int(turn) or None
        B.stage_align(st, o, self.log)
        B.stage_skin(st, o, self.log)
        B.stage_write(st, o, self.log)
        self._adopt()
        return self._summary()

    def texture_from_pictures(self, sheet=None, front=None, back=None, left=None, right=None, angle=None, repair: bool = True) -> dict:
        """Paints the made model's picture from pictures of the character through the H9 BMP Generator (core/pictures.py), then
        the look check against the pictures and (repair) the self-repair. Its files go to <work>\\_pictures\\<name>."""
        from core import pictures as PI
        st = self.sc.stage
        if st.mdl_bytes is None:
            raise ValueError("make the model first (the make tool)")
        work = os.path.join(self.work, "_pictures", self.name)
        n0 = len(self.log_lines)
        kept = PI.start(st, self.opt, PI.source_from(sheet, front, back, left, right, angle), work, self.log, bool(repair))
        PI.cleanup(st)
        self._adopt()
        rep = (st.pictures or {}).get("report") or {}
        return {"look": PI.numbers(st.qa), "summary": PI.summary(st.qa), "kept": kept, "pose": rep.get("pose"),
                "fits": rep.get("pictures"), "fit_repair": rep.get("repair"), "log": self.log_lines[n0:]}

    def _summary(self) -> dict:
        st = self.sc.stage
        P = st.params
        return {"triangles": int(len(st.mesh.tris)), "vertices": int(len(st.mesh.verts)), "bytes": len(st.mdl_bytes),
                "fit": {k: round(float(getattr(P, k)), 2) for k in FIT_NAMES},
                "scale": round(float(st.info.scale), 3), "turned": bool(st.info.turned),
                "log": self.log_lines[-12:]}

    # ---- pictures ---------------------------------------------------------------------------------------------------------
    def _animation(self, a) -> int:
        d = self.sc.donor
        if a is None:
            return self.sc.seq_index()
        if isinstance(a, str) and not a.strip().lstrip("-").isdigit():
            for i, x in enumerate(d.sequences):
                if x["label"] == a:
                    return i
            raise ValueError("no animation %r (the donor tool lists them)" % a)
        i = int(a)
        if not 0 <= i < len(d.sequences):
            raise ValueError("animation %d does not exist (0..%d)" % (i, len(d.sequences) - 1))
        return i

    def render(self, view: str = "compare", animation=None, frame: float = 0.0, yaw: float = 20.0, pitch: float = 8.0, zoom: float = 1.0,
               size: tuple = (900, 520), mode: str = "tex", wire: bool = False, skeleton: bool = False, hitboxes: bool = False,
               stretch: bool = False, bone: str = "(all)", ghost: bool = True) -> bytes:
        s = self.sc
        s.v_seq.set(str(self._animation(animation)))
        s.v_frame.set(float(frame))
        if mode not in ("tex", "flat", "normal"):
            raise ValueError("mode is tex, flat or normal")
        s.v_mode.set({"tex": "Textured", "flat": "Flat", "normal": "Normals"}[mode])
        s.v_wire.set(bool(wire))
        s.v_skel.set(bool(skeleton))
        s.v_hit.set(bool(hitboxes))
        s.v_stretch.set(bool(stretch))
        s.v_ghost.set(bool(ghost))
        s.v_bone.set(bone)
        pick = {"input": [s.scene_input], "donor": [s.scene_donor], "aligned": [s.scene_aligned], "skin": [s.scene_skin],
                "result": [s.scene_result], "compare": [s.scene_donor, s.scene_result],
                "all": [s.scene_input, s.scene_donor, s.scene_result]}
        if view not in pick:
            raise ValueError("view is one of: %s" % ", ".join(pick))
        scenes = [f() for f in pick[view]]
        if view in ("input", "aligned", "skin", "result") and scenes[0] is None:
            raise ValueError("load a model first (the load tool)" if view == "input" else "make the model first (the make tool)")
        scenes = [x for x in scenes if x is not None]
        w, h = int(size[0]), int(size[1])
        if not (64 <= w <= 2400 and 64 <= h <= 1600):
            raise ValueError("size is 64..2400 by 64..1600")
        n = len(scenes)
        tw = max(32, w // n)
        out = Image.new("RGB", (tw * n, h))
        for i, sc in enumerate(scenes):
            cam = R.fit_camera(sc.bounds, float(yaw), float(pitch), 30.0, margin=1.12)
            cam.dist = cam.dist / max(0.1, float(zoom))
            img = R.render(sc.layers, cam, tw, h, sc.textures, sc.mode, sc.wire)
            if sc.lines:
                img = R.draw_lines(img, cam, sc.lines, sc.line_color)
            if sc.points:
                img = R.draw_points(img, cam, sc.points, labels=sc.point_labels)
            im = Image.fromarray(np.asarray(img, dtype=np.uint8))
            dr = ImageDraw.Draw(im)
            dr.text((8, 6), sc.label, fill=(255, 83, 20))
            dr.text((8, 20), sc.sublabel, fill=(190, 160, 200))
            out.paste(im, (i * tw, 0))
        buf = io.BytesIO()
        out.save(buf, "PNG")
        return buf.getvalue()

    def sheet(self, view: str = "result", animation=None, frame: float = 0.0, size: int = 340, **kw) -> bytes:
        """Four views of one pose, side by side: front, side, back and three-quarter."""
        tiles = [Image.open(io.BytesIO(self.render(view, animation, frame, yaw, 8.0, size=(size, int(size * 1.4)), **kw)))
                 for yaw in (90, 0, 270, 55)]
        w, h = tiles[0].size
        out = Image.new("RGB", (w * 4, h))
        for i, t in enumerate(tiles):
            out.paste(t, (i * w, 0))
        buf = io.BytesIO()
        out.save(buf, "PNG")
        return buf.getvalue()

    # ---- check, save ------------------------------------------------------------------------------------------------------
    def check(self, holes: bool = True, poses: int = 24) -> dict:
        s = self.sc
        st = s.stage
        if st.mdl_bytes is None:
            raise ValueError("make the model first")
        m = Mdl(st.mdl_bytes)
        res = [{"ok": bool(ok), "text": msg} for ok, msg in V.check_file(st.mdl_bytes, st.out_donor or st.donor or s.donor, len(st.mesh.tris))]
        rep, rep_d = V.stretch_report(m), V.stretch_report(s.donor)
        out = {"checks": res, "all_ok": all(r["ok"] for r in res),
               "stretch": {"poses": rep["poses"], "worst": round(float(rep["worst"]), 1), "p99": round(float(rep["p99"]), 1),
                           "donor_worst": round(float(rep_d["worst"]), 1), "donor_p99": round(float(rep_d["p99"]), 1)},
               "worst_poses": [{"animation": lab, "stretch": round(float(w), 1), "frame": int(fr)} for lab, w, fr, _ in rep["top"][:6]]}
        if holes:
            ps = V.sample_poses(m, stride=32)
            step = max(1, len(ps) // max(1, int(poses)))
            r = V.hole_report(m, ps[::step], ppu=4.0)
            wp = None
            if r["worst_pose"]:
                si, fr, ang = r["worst_pose"]
                wp = {"animation": m.sequences[si]["label"], "frame": int(fr), "yaw": int(ang)}
            out["see_through_pixels"] = {"total": int(r["total"]), "worst_in_a_view": int(r["worst"]), "poses_looked_at": int(r["poses"]),
                                         "worst_pose": wp}
        return out

    def save(self, path_b: bool = False, sources: bool = False, install: bool = False) -> dict:
        s = self.sc
        st = s.stage
        if st.mdl_bytes is None:
            raise ValueError("make the model first")
        if install and not self.game:
            raise ValueError("the server was started without --game, so it may not install into the game")
        out = X.save_all(st, s.donor, self.work, self.name, bool(path_b), bool(sources or path_b), self.log)
        res = {"saved": str(out), "files": sorted(os.listdir(out))}
        if install:
            res["installed"] = str(X.install(st, self.game, self.name))
        return res
