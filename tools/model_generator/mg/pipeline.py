"""The whole job: AI pictures of a character in, a GoldSrc / The Specialists playermodel out.

    views    every figure cut off its backdrop, with its side (mg/views.py, the BMP generator's cut-out)
    carve    the body from the outlines (mg/carve.py)
    triposr  when installed (or --shape triposr): TripoSR's 3D guess from the front picture (mg/triposr.py), put in the
             carving's frame and cut to every view's outline (mg/fuse.py); the carving-only model is made beside it, for the
             comparison pictures (NAME_compare_*.png)
    blender  with --shape blender: MakeHuman's base body fitted to the pictures (mg/basefit.py), bound to the skeleton with
             Blender's automatic weights and cut down in Blender (mg/blbody.py, mg/bl/finish.py); the carving only gives the
             frame and the views' places, and the shaping, the binding and the self-repair of the carving are not done
    mesh     player scale, the triangle budget, the layout, the texture painted from the views (mg/mesh.py)
    rig      the mesh on the skeleton: The Specialists' own (models\\player.mdl) or a donor's (mg/rig.py)
    repair   the self-repair of the mesh, the rig and the texture (mg/repair.py), on by default, donor or not
    smak     the .mdl written by SMAK (mg/smak.py), read back and checked; with the self-repair, the model before it too, for
             the before and after pictures (mg/preview.py)

make() returns a dict with every number and path; report() makes it plain data for JSON.
ASCII only.
"""
from __future__ import annotations

import json
import os
import re
import shutil
import tempfile
import time

import numpy as np
from PIL import Image

from mg import carve as C
from mg import depth as DP
from mg import mesh as M
from mg import paths
from mg import views as VW


def safe_name(s: str) -> str:
    s = re.sub(r"[^A-Za-z0-9_-]+", "_", s).strip("_")
    return s[:40] or "model"


def _write_mdl(skeleton, path, name, bound, made, bmp, work, preview, log):
    from mg import rig as RG
    from mg import smak as SK
    rep = SK.build(skeleton, path, name, bound, made.uv, made.faces, bmp, work, preview, log)
    tris, back, err = RG.readback(path, bound, len(made.faces))
    return rep, {"tris": tris, "bones": back.nbones, "sequences": len(back.sequences), "error": err}


def make(pictures: list, out: str, name: str | None = None, views: list | None = None, triangles: int = 2000, size: int = 512,
         voxels: int = C.VOXELS, height: float = 72.0, donor: str | None = None, game: str | None = None, pose: str = "match",
         mdl: bool = True, even_light: bool = True, fill: str = "mirror", check_pictures: bool = True, dither: bool = False,
         preview: bool = True, log=print, repair: bool = True, shaping: bool = True, shape: str = "carve",
         compare: bool = True, device: str = "auto", part_outlines: bool = True, parts_dir: str | None = None,
         blender: str | None = None, weights: str = "makehuman", from_blend: str | None = None, export_blend: bool | None = None, polish: float = 0.0, focus: str = "",
         mend: bool = True, loop_steps: int | None = None, loop_minutes: float | None = None, helper=None) -> dict:
    """from_blend: a NAME.blend this make wrote before, fixed by hand (h9modelgen finish): its mesh and weights are taken as they
    are (the pictures still give the paint); the shape is blender."""
    t0 = time.time()
    if from_blend:
        shape = "blender"
    from mg import gpu
    gpu.use(log)
    for p in pictures:
        if not os.path.isfile(p):
            raise ValueError("no such file: %s" % p)
    name = safe_name(name or os.path.splitext(os.path.basename(pictures[0]))[0])
    skeleton = None
    if mdl:
        from mg import smak as SK
        miss = SK.available()
        if miss:
            raise RuntimeError(miss + "; or make only the mesh (--no-mdl)")
        skeleton = donor or (str(paths.default_skeleton(game)) if paths.default_skeleton(game) else None)
        if skeleton is None:
            raise RuntimeError("no skeleton found: give the game's ts folder (--game) so its models\\player.mdl is used, or a donor "
                               "model (--donor); or make only the mesh (--no-mdl)")
        if not os.path.isfile(skeleton):
            raise ValueError("no such file: %s" % skeleton)
    use = shape_choice(shape, blender)
    if use == "blender" and not mdl:
        raise ValueError("--shape blender makes the body on the skeleton: it needs the .mdl (no --no-mdl)")
    vs = VW.from_pictures(pictures, views, log)
    log("views: %s" % ", ".join("%s (%s, %dx%d)" % (v.label, v.source, v.rgb.shape[1], v.rgb.shape[0]) for v in vs))
    carved, vs = _carve(vs, voxels, donor or skeleton or paths.default_skeleton(game), pose, log)
    gaps_px = 0
    if mdl and part_outlines and use != "blender" and any(v.like is None for v in vs):
        # (only where the backdrop could not be measured: the measured cut-out has its gaps already) backdrop showing through the cut-out between an arm and the body (parts.backdrop_gaps) is a real gap: the views lose
        # those pixels and the body is carved again, so the gap stays open in 3D
        from mg import parts as PT
        from mg import rig as RG0
        m0 = M.build(carved, vs, name, height, triangles, size, even_light, fill, lambda m: None)
        b0 = RG0.bind(RG0.load(skeleton), m0.pos, m0.faces, pose, lambda m: None)
        labs0 = PT.outlines(vs, m0, b0, carved, lambda m: None)
        if parts_dir:
            labs0 = [l if l is not None else a for l, a in zip(PT.read(vs, parts_dir, name), labs0)]
        for v, lab in zip(vs, labs0):
            gap = (v.alpha > 0.5) & (lab == 0)
            if gap.any():
                v.alpha = np.where(gap, 0.0, v.alpha).astype(np.float32)
                gaps_px += int(gap.sum())
        if gaps_px:
            log("parts: %d pixels of backdrop between the arms and the body taken out of the cut-outs; carved again" % gaps_px)
            carved, vs = _carve(vs, voxels, skeleton, pose, log)
    log("shape: %s" % {"triposr": "TripoSR's guess cut to the outlines", "blender": "the base body fitted to the pictures, bound and "
                       "cut down in Blender"}.get(use, "the carving"))
    fused = None
    blres = None
    if use == "blender":
        from mg import blbody as BB
        from mg import rig as RG
        if from_blend:
            blres = BB.from_blend(from_blend, vs, carved, RG.load(skeleton), name, out, height, size, even_light, fill, pose,
                                  blender, log)
        else:
            blres = BB.make(vs, carved, RG.load(skeleton), name, out, height, triangles, size, even_light, fill, pose, blender,
                            log, weights, repair)
        shaping = False
    if use == "triposr":
        from mg import fuse as FU
        from mg import triposr as TR
        fv = min(vs, key=lambda v: min(v.angle % 360.0, 360.0 - v.angle % 360.0))
        log("triposr: from the %s picture (%s)" % (fv.label, fv.source))
        guess = TR.run(fv.rgb, fv.alpha, log=log, device=device)
        carved, fused = FU.fuse(carved, guess, vs, log)
        fused["device"] = "gpu" if guess.device == "cuda" else "cpu"
        fused["gpu_peak_gb"] = round(guess.gpu_peak_gb, 3)
        shaping = False
    shaped = None
    if blres is not None:
        made = blres.made
    elif shaping and not DP.needed(vs):        # (a depth taken from the donor has no corners of a visual hull to take off)
        from mg import shape as SH
        unshaped = M.build(carved, vs, name, height, triangles, size, even_light, fill, lambda m: None)
        m0 = SH.measure(unshaped, vs)
        carved, steps = SH.apply(carved, vs, log)
        made = M.build(carved, vs, name, height, triangles, size, even_light, fill, log)
        m1 = SH.measure(made, vs)
        log("shaping: before %s" % SH.summary(m0))
        log("shaping: after  %s" % SH.summary(m1))
        shaped = {"steps": steps, "before": m0, "after": m1, "unshaped": unshaped}
    else:
        made = M.build(carved, vs, name, height, triangles, size, even_light, fill, log)
    os.makedirs(out, exist_ok=True)
    r = {"name": name, "views": vs, "carved": carved, "bound": None, "smak": None, "readback": None, "skeleton": skeleton,
         "shaping": shaped, "shape": use, "triposr": fused, "compare": None,
         "repair": None, "previews": [], "blender": None}
    files = {}
    bound = None
    if blres is not None:
        bound = blres.bound
        r["blender"] = blres
        files["blend"] = blres.blend
        for n in bound.notes:
            log("  " + n)
    elif mdl:
        from mg import rig as RG
        sk = RG.load(skeleton)
        log("skeleton: %s (%d bones, %d animations)%s" % (skeleton, sk.nbones, len(sk.sequences), " (the donor's)" if donor else
                                                          ", The Specialists' own"))
        bound = RG.bind(sk, made.pos, made.faces, pose, log)
        bound.faces = made.faces
        if repair:
            from mg import repair as RP
            labels = None
            if part_outlines:
                from mg import parts as PT
                labels = PT.read(vs, parts_dir, name) if parts_dir else [None] * len(vs)
                auto = PT.outlines(vs, made, bound, carved, log)
                labels = [l if l is not None else a for l, a in zip(labels, auto)]
                os.makedirs(out, exist_ok=True)
                files["parts"] = PT.save(vs, labels, out, name)
            rr = RP.run(carved, made, bound, sk, vs, triangles, log, labels=labels)
            r["repair"] = rr
            first_made, first_bound = rr["before"].made, rr["before"].bound
            made, bound, carved = rr["after"].made, rr["after"].bound, rr["after"].carved
            r["carved"] = carved
        if repair:
            from mg import sweep as SW
            fl = [w for w in focus.split(",") if w.strip()]
            bound, r["sweep"] = SW.run(made, bound, log, fl)
            if polish > 0:
                from mg import polish as PO
                bound, r["polish"] = PO.run(made, bound, log, polish, fl)
            rr["after"] = RP.rescore(rr["after"], made, bound)
            if mend and rr["after"].vparts is not None:
                made, bound = _mend(r, rr, made, bound, sk, vs, triangles, out, name, blender, fl, log)
                if loop_steps != 0:
                    made, bound = _loop(r, rr, made, bound, skeleton, vs, triangles, out, name, blender, loop_steps, loop_minutes, log, helper)
        for n in bound.notes:
            log("  " + n)
        if export_blend is None:                       # by default: when Blender is there (the model folder, BLENDER_PATH, installed)
            from mg import blender as BL
            export_blend = BL.find(blender) is not None
        if repair:                                 # what `repair`, `mend` and `finish NAME.blend` need later (mg/touch.py), Blender or not
            from mg import touch as TC
            try:
                TC.save(out, name, made, bound, rr["after"], skeleton, vs, triangles)
                files["state"] = os.path.join(TC.folder(out, name), "state.npz")
            except OSError as e:
                log("state: not written (%s)" % e)
        if export_blend:
            from mg import hullblend as HB
            try:
                files["blend"] = HB.export(made, bound, sk, out, name, blender, log)
                log("blend: %s (the made mesh with its bones, for hand fixes: h9modelgen finish)" % files["blend"])
            except Exception as e:  # noqa: BLE001  (an extra: the model is made without it, Blender missing or not)
                log("blend: skipped, no NAME.blend written (%s)" % str(e).splitlines()[0][:160])
    elif repair:
        log("self-repair: only the texture's, without a skeleton (--no-mdl): the views placed again")
        fits, _ = M.refit(made, vs)
        cand = M.repaint(made, vs, log=lambda m: None, fits=fits)
        if M.look(cand)["score"] < M.look(made)["score"] * 0.99:
            made = cand
            log("self-repair: views placed again -- kept")
    seen = made
    if use == "blender" and made.pos_paint is not None:
        # the Blender body was turned onto the skeleton's pose after its fit: its outlines and check pictures are measured
        # where it stood in the pictures, as it is painted
        import copy
        seen = copy.copy(made)
        seen.pos = made.paint_pos()
    ov = M.silhouette_overlap(seen, vs)
    log("outlines of the made mesh against the pictures: %s" % ", ".join("%s %.3f" % (v.label, o) for v, o in zip(vs, ov)))
    files.update(M.save(made, out, name, dither))
    from core import look as LK
    lk = M.look(made, np.asarray(Image.open(files["bmp"]).convert("RGB")))
    log(LK.summary(lk))
    if check_pictures:
        files["check"] = os.path.dirname(M.check_pictures(seen, vs, os.path.join(out, name + "_check"))[0])
    if shaped is not None and preview:
        from mg import preview as PV
        files["preview_shaping"] = PV.picture_beside(vs, [shaped["unshaped"], made], ["before the shaping", "after the shaping"],
                                                     os.path.join(out, name + "_preview_shaping.png"))
    r.update(made=made, overlap=ov, files=files, look=lk)
    if mdl:
        mdl_path = os.path.join(out, name + ".mdl")
        for p in pictures + [skeleton]:
            if os.path.abspath(p).lower() == os.path.abspath(mdl_path).lower():
                raise ValueError("the output would write over an input: %s" % p)
        bl_rp = blres.repair if blres is not None else None
        after_png = os.path.join(out, name + ("_preview_after.png" if r["repair"] or bl_rp else "_preview.png")) if preview else None
        rep, rb = _write_mdl(skeleton, mdl_path, name, bound, made, files["bmp"], out, after_png, log)
        log("smak: %d triangles, %d points, %d bones, %d animations; check %s%s"
            % (rep["tris"], rep["verts"], rep["bones"], rep["sequences"], "PASS" if rep["ok"] else "FAIL",
               ("; " + "; ".join(rep["errors"])) if rep["errors"] else ""))
        for w in rep["warnings"][:6]:
            log("  smak warning: " + w)
        log("read back: %d triangles, %d bones, %d animations; its points sit within %.3f units of the mesh put in"
            % (rb["tris"], rb["bones"], rb["sequences"], rb["error"]))
        files["mdl"] = mdl_path
        if after_png:
            files["preview_after" if r["repair"] or bl_rp else "preview"] = after_png
        r.update(bound=bound, smak=rep, readback=rb)
        if r["repair"] and preview:
            r["previews"] = _previews(skeleton, out, name, first_made, first_bound, bound, after_png, log)
        elif bl_rp and preview:
            r["previews"] = _previews(skeleton, out, name, bl_rp["before"][0], bl_rp["before"][1], bound, after_png, log)
            files.update({"preview_" + os.path.splitext(os.path.basename(p))[0].split("_preview_")[-1]: p for p in r["previews"]})
        _smak(r, skeleton, triangles, out, name, bound, log)
    if use == "triposr" and compare and mdl:
        r["compare"] = _compare(pictures, out, name, views, r, dict(triangles=triangles, size=size, voxels=voxels, height=height,
                                donor=donor, game=game, pose=pose, even_light=even_light, fill=fill, dither=dither,
                                repair=repair), log)
        files.update(r["compare"]["files"])
    from mg import checks as CK
    # the checks against the pictures measure the Blender body where it stood in them (seen), as its outlines are measured
    r["checks"] = CK.run(dict(r, made=seen) if seen is not made else r, triangles)
    log(CK.summary(r["checks"]))
    r["backdrop"] = CK.backdrop_line(r)
    log(r["backdrop"])
    r["guessed"] = DP.line(vs)
    if r["guessed"]:
        log(r["guessed"])
    if r.get("loop") and r["loop"].get("broken") and preview and "state" in files:
        from mg import heal as HL
        try:
            for p in HL.pictures(r["loop"], out, name):
                log("still broken: %s" % p)
        except Exception as e:  # noqa: BLE001
            log("no picture of the broken places (%s)" % str(e).splitlines()[0][:160])
    broken = bool(r.get("loop") and not r["loop"]["repaired"] or r.get("smak_test") and not r["smak_test"]["ok"])
    r["finished"] = not broken
    rp = os.path.join(out, name + "_report.json")
    with open(rp, "w", encoding="ascii") as f:
        json.dump(report(r), f, indent=1)
    files["report"] = rp
    r["seconds"] = time.time() - t0
    log("%s in %.1f s" % ("made, but NOT FINISHED: see what is still broken above," if broken else "done", r["seconds"]))
    return r


def _mend(r, rr, made, bound, sk, vs, triangles, out, name, blender, focus, log):
    """The mend in Blender (mg/blmend.py), when Blender is there: (made, bound), better or as they were. Never fails a make."""
    from mg import blender as BL
    from mg import blmend as BLM
    from mg import repair as RP
    if BL.find(blender) is None:
        log("mend: skipped, no Blender found (the self-repair's own mesh stays)")
        r["mend"] = {"kept": False, "why": "no Blender"}
        return made, bound
    try:
        made2, bound2, vp, r["mend"] = BLM.run(made, bound, vs, rr["after"], triangles, out, name, blender, log, focus)
    except Exception as e:  # noqa: BLE001  (an extra: without it the self-repair's own mesh stays)
        log("mend: skipped (%s)" % str(e).splitlines()[0][:200])
        r["mend"] = {"kept": False, "why": str(e).splitlines()[0][:200]}
        return made, bound
    if r["mend"]["kept"]:
        st = RP.rescore(rr["after"], made2, bound2, vp)
        st = RP.clean_backdrop(st, vs, rr["tried"], log)
        rr["after"] = st
        made, bound = st.made, st.bound
    return made, bound


def _smak(r, skeleton, triangles, out, name, bound, log):
    """SMAK's last word on the written .mdl: tested, what is wrong in the file mended in it, tested again; r["smak_test"], and the loop's report."""
    from mg import heal as HL
    from mg import smaktest as ST
    from mg import touch as TC
    lp = r.get("loop")
    try:
        f = os.path.join(out, name + ".mdl")
        t = ST.test(f, skeleton, triangles, os.path.join(out, name + "_check"), sk=bound.skel, work=TC.folder(out, name))
        if not t["ok"]:
            t, tried = HL.on_file(out, name, skeleton, triangles, t, log, bound.skel)
            if lp and not lp.get("failed"):
                lp["tried"] += tried
                lp["kept"] += sum(x["kept"] for x in tried)
        r["smak_test"] = t
        if t.get("picture"):
            r["files"]["poses"] = t["picture"]
        if lp and not lp.get("failed"):
            HL.finish(lp, t)
            HL.save(lp, out, name)
        for line in ST.words(t):
            log(line)
    except Exception as e:  # noqa: BLE001  (the model is written; that it was not tested is said, and it does not count as finished)
        log("SMAK's test of the written model did not run (%s): it is NOT known to be good" % str(e).splitlines()[0][:200])
        r["smak_test"] = {"ok": False, "rows": [], "failed": str(e).splitlines()[0][:200]}


def _loop(r, rr, made, bound, skeleton, vs, triangles, out, name, blender, steps, minutes, log, helper=None):
    """The repair loop (mg/heal.py): what is still broken mended place by place, or named. (made, bound), better or as they were; the model
    as it was before the loop is kept (undo). Never fails a make."""
    from mg import heal as HL
    from mg import repair as RP
    from mg import touch as TC
    w = TC.Work(made, bound, rr["after"].vparts, vs, triangles, out, name, blender)
    try:
        w2, r["loop"] = HL.run(w, HL.STEPS if steps is None else steps, HL.MINUTES if minutes is None else minutes, log, skeleton, helper)
        if r["loop"]["kept"]:
            TC.write(w, skeleton, lambda m: None, blend=False)
            TC._keep(out, name)
            log("repair loop: the model before it is kept in %s" % TC._undo_dirs(out, name)[0][-1])
    except Exception as e:  # noqa: BLE001  (an extra: without it the model stays as it was, and says it was not looked at)
        log("repair loop: stopped by a fault of its own, nothing changed (%s)" % str(e).splitlines()[0][:200])
        r["loop"] = {"repaired": False, "kept": 0, "broken": [], "failed": str(e).splitlines()[0][:200]}
        return made, bound
    if w2 is not w:
        st = RP.rescore(rr["after"], w2.made, w2.bound, w2.vparts)
        rr["after"] = st = RP.clean_backdrop(st, vs, rr["tried"], log)
        return st.made, st.bound
    return made, bound


def outlines_only(pictures: list, out: str, name: str | None = None, views: list | None = None, game: str | None = None,
                  donor: str | None = None, pose: str = "match", log=print) -> list:
    """Only the part outlines (README.txt PART OUTLINES): the figures carved, shaped, cut down and bound as a make does, then
    NAME_parts_<view>.png and NAME_parts_overlay_<view>.png written to out, for correcting by hand before a make. Returns
    the files written."""
    from mg import parts as PT
    from mg import rig as RG
    from mg import shape as SH
    name = safe_name(name or os.path.splitext(os.path.basename(pictures[0]))[0])
    skeleton = donor or (str(paths.default_skeleton(game)) if paths.default_skeleton(game) else None)
    if skeleton is None:
        raise RuntimeError("no skeleton found: give the game's ts folder (--game) or a donor model (--donor)")
    vs = VW.from_pictures(pictures, views, log)
    carved, vs = _carve(vs, C.VOXELS, skeleton, pose, log if DP.needed(vs) else lambda m: None)
    if not DP.needed(vs):
        carved, _ = SH.apply(carved, vs, lambda m: None)
    made = M.build(carved, vs, name, log=lambda m: None)
    bound = RG.bind(RG.load(skeleton), made.pos, made.faces, pose, lambda m: None)
    labels = PT.outlines(vs, made, bound, carved, log)
    os.makedirs(out, exist_ok=True)
    files = PT.save(vs, labels, out, name)
    log("parts: written %d pictures to %s" % (len(files), out))
    return files


def _carve(vs, voxels, skeleton, pose, log):
    """(the carving, the views): from the outlines, or with the donor's depth when they are of one line of sight (mg/depth.py)."""
    if DP.needed(vs):
        return DP.carve(vs, voxels, None if skeleton is None else str(skeleton), pose, log)
    return C.carve(vs, voxels, log=log), vs


def shape_choice(shape: str, blender: str | None = None) -> str:
    """carve (the default): the carving. triposr: TripoSR's guess cut to the outlines, or an error when it is not installed.
    blender: the base body in Blender, or an error when Blender or the base body is missing. auto: TripoSR when it is
    installed, else the carving."""
    from mg import triposr as TR
    shape = (shape or "carve").lower()
    if shape not in ("auto", "triposr", "carve", "blender"):
        raise ValueError("--shape is auto, triposr, carve or blender (given: %s)" % shape)
    if shape == "blender":
        from mg import basemesh as BM
        from mg import blender as BL
        if BL.find(blender) is None:
            raise RuntimeError("Blender is " + BL.status(blender))
        if not BM.available():
            raise RuntimeError("the base body is " + BM.status())
        return shape
    if shape == "auto":
        return "triposr" if TR.available() else "carve"
    if shape == "triposr" and not TR.available():
        raise RuntimeError("TripoSR is " + TR.status())
    return shape


def _compare(pictures, out, name, views, r, opts, log) -> dict:
    """The carving-only model made too (in OUT/carving_only), and the two drawn side by side: picture beside model per view,
    the six-view sheets, and the walk, run, crouch walk and idle strips."""
    from mg import deform as DF
    from mg import preview as PV
    from mg import rig as RG
    from mg import shape as SH
    sub = os.path.join(out, "carving_only")
    log("compare: the carving-only model, in %s" % sub)
    co = make(pictures, sub, name, views, mdl=True, check_pictures=False, preview=True, shape="carve", compare=False,
              log=lambda m: log("  carving only: " + m), **opts)
    vs, made = r["views"], r["made"]
    labels = ("CARVING ONLY", "TRIPOSR + CARVING")
    files = {"compare_pictures": PV.picture_beside(vs, [co["made"], made], ["carving only", "TripoSR + carving"],
                                                   os.path.join(out, name + "_compare_pictures.png"))}
    a = co["files"].get("preview_after") or co["files"].get("preview")
    b = r["files"].get("preview_after") or r["files"].get("preview")
    if a and b and os.path.isfile(a) and os.path.isfile(b):
        files["compare_sides"] = PV.side_by_side(a, b, os.path.join(out, name + "_compare_sides.png"), labels)
    keys = DF.key_frames(RG.load(r["skeleton"]))
    for p in PV.before_after(co["files"]["mdl"], r["files"]["mdl"], keys, out, name, log, labels, tag="compare_"):
        files["compare_" + os.path.splitext(os.path.basename(p))[0].split("_preview_compare_")[-1]] = p
    m0, m1 = SH.measure(co["made"], vs), SH.measure(made, vs)
    log("compare: carving only      %s" % SH.summary(m0))
    log("compare: TripoSR + carving %s" % SH.summary(m1))
    for k, p in files.items():
        log("preview: %s" % p)
    out_r = {"carving_only": m0, "triposr": m1, "files": files, "carving_only_report": co["files"].get("report")}
    if r.get("repair") and co.get("repair"):
        from mg import repair as RP
        out_r["self_repair"] = {"carving_only": RP.public(co["repair"]), "triposr": RP.public(r["repair"])}
    return out_r


def _previews(skeleton, out, name, first_made, first_bound, bound, after_png, log) -> list:
    """The model before the self-repair written to a temporary folder, drawn beside the one after it."""
    from mg import deform as DF
    from mg import preview as PV
    from mg import rig as RG
    tmp = tempfile.mkdtemp(prefix="h9modelgen-before-", dir=out)
    made_list = []
    try:
        bmp = os.path.join(tmp, name + ".bmp")
        idx, pal = M.eight_bit(first_made.texture)
        from core import output as O
        with open(bmp, "wb") as f:
            f.write(O.bmp_bytes(idx, pal))
        before_mdl = os.path.join(tmp, name + ".mdl")
        before_png = os.path.join(out, name + "_preview_before.png")
        _write_mdl(skeleton, before_mdl, name, first_bound, first_made, bmp, tmp, before_png, lambda m: None)
        made_list.append(before_png)
        if after_png and os.path.isfile(after_png):
            made_list.append(after_png)
            made_list.append(PV.side_by_side(before_png, after_png, os.path.join(out, name + "_preview_sides.png")))
        keys = DF.key_frames(RG.load(skeleton))
        made_list += PV.before_after(before_mdl, os.path.join(out, name + ".mdl"), keys, out, name, log)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    for p in made_list:
        log("preview: %s" % p)
    return made_list


def report(r: dict) -> dict:
    c, m, b = r["carved"], r["made"], r["bound"]
    out = {
        "name": r["name"],
        "backdrop": r.get("backdrop"),
        "matte": [dict({"view": v.label}, **(v.matte or {"how": "once", "why": "not measured"})) for v in r["views"]],
        "views": [{"label": v.label, "angle": v.angle, "source": v.source, "size": [int(v.rgb.shape[1]), int(v.rgb.shape[0])],
                   "shift_px": round(float(s), 2), "carved_overlap": round(float(o), 4), "mesh_overlap": round(float(mo), 4)}
                  for v, s, o, mo in zip(r["views"], c.shifts, c.overlap, r["overlap"])],
        "voxels": c.voxels, "dropped": round(c.dropped, 4), "notes": c.notes + m.notes,
        "mesh": {"triangles": int(len(m.faces)), "points": int(len(m.pos)), "height": m.height,
                 "texture": {k: (round(v, 4) if isinstance(v, float) else v) for k, v in m.stats.items()}},
        "look": _public_look(r["look"]),
        "skeleton": r["skeleton"],
        "pose": None if b is None else {"spec": b.pose, "label": b.pose_label, "overlap": round(b.overlap, 4),
                                         "ranking": [[round(o, 4), s, l] for o, s, l in b.ranking], "bones": b.recipe},
        "smak": r["smak"],
        "readback": r["readback"],
        "shaping": None if not r.get("shaping") else {
            "steps": r["shaping"]["steps"],
            "before": {"mean": round(r["shaping"]["before"]["mean"], 4), "views": r["shaping"]["before"]["views"],
                       "worst": r["shaping"]["before"]["worst"]},
            "after": {"mean": round(r["shaping"]["after"]["mean"], 4), "views": r["shaping"]["after"]["views"],
                      "worst": r["shaping"]["after"]["worst"]}},
        "self_repair": None,
        "checks": r.get("checks"),
        "mend": r.get("mend"),
        "repair_loop": r.get("loop"),
        "smak_test": r.get("smak_test"),
        "finished": r.get("finished"),
        "guessed": r.get("guessed") or None,
        "shape": r.get("shape"),
        "triposr": r.get("triposr"),
        "compare": None if not r.get("compare") else {k: v for k, v in r["compare"].items() if k != "files"},
        "previews": r.get("previews", []),
        "files": r["files"],
    }
    if r.get("repair"):
        from mg import repair as RP
        out["self_repair"] = RP.public(r["repair"])
    if r.get("blender"):
        from mg import blbody as BB
        out["blender"] = BB.public(r["blender"])
    return out


def _public_look(lk):
    if not lk:
        return None
    from core import look as LK
    return LK.public(lk)
