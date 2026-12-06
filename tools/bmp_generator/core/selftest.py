"""The self test: proof that a copy of the program works, as opposed to --check which only says the imports resolved.

  1. A made-up character with a known, detailed texture (core.testmodel) is written as a small GoldSrc .mdl with two textures.
  2. It is rendered without lighting from the front and from the back, each at its own scale, roll and offset, on a plain backdrop
     with a little noise, and saved as plain RGB pictures (so the built in matting is used).
  3. The whole job runs on those pictures, as `h9bmpgen make` does (no light evening: the renders have no light in them).
  4. Checks: each matte against the true outline (overlap at least 0.97), each fit against the true scale (within 1%), roll (within
     0.5 degrees) and place (within 2 pixels), and the made texture against the known one on the texels the pictures see:
     mean difference at most MEAN_MAX and 90th percentile at most P90_MAX (0..255 per channel), or 1.3 times what a one texel
     blur of the known texture alone costs (plus 1 and 3) when that is more: very fine detail cannot survive the trip through a
     picture of about the texture's own resolution. The .bmp is 8 bit with 256
     colours, the .mdl copy reads back with the new texture in its slot and every other byte the same, the input files are
     untouched, and an output path equal to an input path is refused.
  5. The same character as a .glb (a mesh with its own picture) gets a 256 texture made from the same pictures, checked the same way.
  6. Optionally a real .mdl (--model): its own texture is the known one; it is rendered from the front and back (the model 1300
     pixels tall, so the pictures hold the textures' detail) and made again, checked the same way.
  7. The window opens once (hidden), unless --no-window.
ASCII only.
"""
from __future__ import annotations

import hashlib
import os
import shutil
import tempfile
import time

import numpy as np
from PIL import Image

MEAN_MAX = 8.0
P90_MAX = 22.0
HEAD_BIGGER = 1.15       # the self-repair test: the pictures' head this much bigger than the model's


def _sha(p):
    return hashlib.sha1(open(p, "rb").read()).hexdigest()


def _compare(sub, res, known, say, result, tag):
    for t in res.textures:
        o = known[t.slot].astype(np.float64)
        if o.shape[:2] != t.rgb.shape[:2]:
            o = np.asarray(Image.fromarray(known[t.slot]).resize((t.rgb.shape[1], t.rgb.shape[0]), Image.LANCZOS), dtype=np.float64)
        seen = t.source == 1
        e = np.abs(t.rgb.astype(np.float64) - o).mean(axis=2)
        if seen.sum() == 0:
            result(False, "%s %s: no texel was seen" % (tag, sub.slots[t.slot].name))
            continue
        mean, p90 = float(e[seen].mean()), float(np.percentile(e[seen], 90))
        # what a one texel blur alone costs this texture: a picture can at best hold the texture at about its own detail, and
        # going texture -> picture -> texture blurs once each way. Very fine, high contrast detail (a face) has a high floor.
        from core import imgops as I
        fl = np.abs(I.blur(o, 1.0) - o).mean(axis=2)[seen]
        lim_mean = max(MEAN_MAX, 1.3 * float(fl.mean()) + 1.0)
        lim_p90 = max(P90_MAX, 1.3 * float(np.percentile(fl, 90)) + 3.0)
        result(mean <= lim_mean and p90 <= lim_p90,
               "%s %s: %d texels seen (%.0f%%), difference from the known texture mean %.2f (limit %.1f), 90%% under %.1f (limit %.1f);"
               " a one texel blur alone gives %.2f / %.1f"
               % (tag, sub.slots[t.slot].name, int(seen.sum()), 100 * t.stats["seen"], mean, lim_mean, p90, lim_p90, float(fl.mean()),
                  float(np.percentile(fl, 90))))


def run(say=print, window: bool = True, work: str | None = None, keep: bool = False, extra_model: str | None = None) -> bool:
    from core import cli
    from core import fit as F
    from core import model as MD
    from core import output as O
    from core import testmodel as TM

    good = True

    def result(ok, msg):
        nonlocal good
        good &= bool(ok)
        say(("ok    " if ok else "FAIL  ") + msg)

    tmp = work or tempfile.mkdtemp(prefix="h9bmpgen-selftest-")
    os.makedirs(tmp, exist_ok=True)
    quiet = lambda m: say("      " + m)  # noqa: E731
    t_all = time.time()
    try:
        t0 = time.time()
        pos, faces, uv, part, texs = TM.character(1.3, 256)
        mdl = TM.write_mdl(os.path.join(tmp, "test.mdl"), pos, faces, uv, part, texs)
        sub = MD.load(mdl)
        known = [s.own for s in sub.slots]
        result(sub.facing == "-y" and sub.pose == "rest" and len(sub.slots) == 2,
               "test model: %d triangles, 2 textures, rest pose found facing %s (%.1f s)" % (sub.tri_count, sub.facing, time.time() - t0))
        truth = {"front": (0.0, 7.0, 3.0, 300.0, 560.0), "back": (180.0, 6.2, -2.0, 330.0, 520.0)}
        pics = []
        sils = {}
        for side, (a, s, th, tx, ty) in truth.items():
            rgb, sil = TM.render_unlit(sub, known, a, s, th, tx, ty, 640, 600)
            p = os.path.join(tmp, "picture_%s.png" % side)
            Image.fromarray(rgb).save(p)
            pics.append((p, side))
            sils[side] = sil
        before = {p: _sha(p) for p in [mdl] + [q for q, _ in pics]}
        out = os.path.join(tmp, "out")
        r = cli.make(mdl, pics, out, even_light=False, log=quiet)
        for (path, side), pic in zip(pics, r["pictures"]):
            a, s, th, tx, ty = truth[side]
            result(F.iou(pic.matte > 0.5, sils[side]) >= 0.97, "%s matte against the true outline: overlap %.4f"
                   % (side, F.iou(pic.matte > 0.5, sils[side])))
            f = pic.fit
            P = sub.pos.reshape(-1, 3)
            X, Y = f.forward(P, with_warp=False)
            Xt, Yt = F.Fit(a, s, th, tx, ty).forward(P, with_warp=False)
            err = float(np.sqrt((X - Xt) ** 2 + (Y - Yt) ** 2).max())
            result(abs(f.s / s - 1) < 0.01 and abs(f.theta - th) < 0.5 and err < 2.0,
                   "%s fit: scale %.3f (true %.3f), roll %.2f (true %.2f), worst point %.2f px from where it belongs"
                   % (side, f.s, s, f.theta, th, err))
        _compare(sub, r["result"], known, say, result, "mdl")

        # the sheet: the two pictures side by side in one JPEG (a turnaround as an image generator lays it out), made into a
        # texture sheet, then the model painted from the sheet's views
        from core import sheet as SH
        both = np.concatenate([np.asarray(Image.open(pics[0][0]).convert("RGB")), np.asarray(Image.open(pics[1][0]).convert("RGB"))], axis=1)
        turn = os.path.join(tmp, "turnaround.jpg")
        Image.fromarray(both).save(turn, quality=88)
        sh = SH.run([turn], os.path.join(tmp, "sheet"), "turn", 512, None, False, False, True, quiet)
        labels = sh["labels"]
        bm = Image.open(sh["files"]["bmp"])
        result(len(labels) == 2 and bm.mode == "P" and bm.size[0] == 512 and bm.size[1] % 8 == 0 and os.path.isfile(sh["files"]["json"]),
               "sheet: %d figures found on one JPEG (%s), an 8 bit %dx%d .bmp and its layout" % (len(labels), ", ".join(labels), *bm.size))
        turn_png = os.path.join(tmp, "turnaround.png")
        Image.fromarray(both).save(turn_png)
        sh2 = SH.run([turn_png], os.path.join(tmp, "sheet_named"), "turn", 512, ["front", "back"], False, False, False, quiet)
        sp = [((lab, rgb, al), ang) for ang, rgb, al, lab in SH.pictures_from_sheet(sh2["files"]["json"])]
        r3 = cli.make(mdl, sp, None, even_light=False, log=quiet)
        _compare(sub, r3["result"], known, say, result, "from the sheet")
        names = sorted(os.path.basename(p) for p in r["written"])
        result({"test_tex0.bmp", "test_tex1.bmp", "test_tex0.png", "test_bmpgen.mdl"} <= set(names), "wrote " + ", ".join(names[:6]) + " ...")
        im = Image.open(os.path.join(out, "test_tex0.bmp"))
        result(im.mode == "P" and im.size == (256, 256) and len(im.getpalette()) // 3 == 256, "the .bmp is 8 bit, %dx%d, 256 colours" % im.size)
        import struct

        from core.mdl_read import Mdl
        copy = Mdl.load(os.path.join(out, "test_bmpgen.mdl"))
        orig = Mdl.load(mdl)
        same = True
        for i, (tn, to) in enumerate(zip(copy.textures, orig.textures)):
            bm = np.asarray(Image.open(os.path.join(out, "test_tex%d.bmp" % i)).convert("RGB"))
            same &= bool(np.array_equal(tn.rgb(), bm)) and (tn.width, tn.height) == (to.width, to.height)
        a_, b_ = bytearray(copy.data), bytearray(orig.data)
        mask = np.ones(len(b_), dtype=bool)
        for i, t in enumerate(orig.textures):
            ti = struct.unpack_from("<i", orig.data, 136 + 48)[0] + 80 * i
            d0 = struct.unpack_from("<i", orig.data, ti + 76)[0]
            mask[d0:d0 + t.width * t.height + 768] = False
        rest_same = len(a_) == len(b_) and bool((np.frombuffer(bytes(a_), np.uint8)[mask] == np.frombuffer(bytes(b_), np.uint8)[mask]).all())
        result(same and rest_same, "the .mdl copy reads back with the new textures in their slots and every other byte unchanged")
        result(all(_sha(p) == h for p, h in before.items()), "the input files are untouched")
        trap = os.path.join(tmp, "trap", "x_tex0.png")
        try:
            O.save(sub, r["result"], os.path.dirname(trap), "x", inputs=[trap], mdl_copy=False, log=lambda m: None)
            refused = False
        except ValueError:
            refused = True
        result(refused and not os.path.exists(trap), "an output path equal to an input path is refused")

        # the self-repair: pictures of the character with its head 15% bigger than the model's; fitted with and without it
        from dataclasses import replace
        head = sub.tex == 1
        Pb = sub.pos.astype(np.float64).copy()
        neck = np.array([0.0, 0.0, float(Pb[head][:, :, 2].min())])
        Pb[head] = neck + (Pb[head] - neck) * HEAD_BIGGER
        big = replace(sub, pos=Pb.astype(np.float32))
        pics_big = []
        for side, (a, s, th, tx, ty) in truth.items():
            rgb, _ = TM.render_unlit(big, known, a, s, th, tx, ty, 640, 640, seed=11)
            p = os.path.join(tmp, "bighead_%s.png" % side)
            Image.fromarray(rgb).save(p)
            pics_big.append((p, side))
        HP, HPt = sub.pos[head].reshape(-1, 3).astype(np.float64), Pb[head].reshape(-1, 3)

        def head_error(res):
            """The mean distance, in picture pixels, from where the fit puts the model's head to where the picture has it."""
            d = []
            for (path, side), pic in zip(pics_big, res["pictures"]):
                a, s, th, tx, ty = truth[side]
                X, Y = pic.fit.forward(HP)
                Xt, Yt = F.Fit(a, s, th, tx, ty).forward(HPt, with_warp=False)
                d.append(np.sqrt((X - Xt) ** 2 + (Y - Yt) ** 2))
            return float(np.concatenate(d).mean())
        t0 = time.time()
        r_off = cli.make(mdl, pics_big, None, even_light=False, repair=False, log=lambda m: None)
        t_off = time.time() - t0
        t0 = time.time()
        r_on = cli.make(mdl, pics_big, None, even_light=False, repair=True, log=quiet)
        t_on = time.time() - t0
        s_off, s_on = r_off["fit_score"]["score"], r_on["fit_score"]["score"]
        e_off, e_on = head_error(r_off), head_error(r_on)
        result(s_on <= s_off * (1 - 0.01) and e_on < e_off and r_on["repair"]["kept"],
               "the head %d%% bigger than the model's: the fit scores %.4f without the self-repair, %.4f with it (kept: %s); the head sits "
               "%.2f px from where the picture has it without, %.2f px with (%.0f s without, %.0f s with)"
               % (round(100 * (HEAD_BIGGER - 1)), s_off, s_on, ", ".join(r_on["repair"]["kept"]) or "nothing", e_off, e_on, t_off, t_on))
        lk = r_on["look"]
        result(lk is not None and 0.0 <= lk["score"] < 1.0 and len(lk["views"]) == 2,
               "the look against the pictures: head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, "
               "%.1f%% shape off" % (lk["head"]["colour"], 100 * lk["head"]["bad"], 100 * lk["head"]["silhouette"], lk["body"]["colour"],
                                     100 * lk["body"]["bad"], 100 * lk["body"]["silhouette"]))
        # a fit state: written once, then the textures made again from it without matting or fitting, and the look command
        state = os.path.join(tmp, "big.fits")
        cli.save_state(state, mdl, r_on["subject"], r_on["pictures"], False, r_on["pose"])
        t0 = time.time()
        r_re = cli.make(mdl, [], None, even_light=False, reuse=state, log=lambda m: None)
        same = all(np.array_equal(a.rgb, b.rgb) for a, b in zip(r_on["result"].textures, r_re["result"].textures))
        lk2 = cli.look(mdl, state, lambda m: None)
        result(same and abs(lk2["head"]["silhouette"] - lk["head"]["silhouette"]) < 1e-6,
               "make --reuse gives the same textures from the fit state (%.1f s), and look the same shape numbers" % (time.time() - t0))

        # the mirror: only the front picture, mirror fill
        r2 = cli.make(mdl, [pics[0]], None, even_light=False, fill="mirror", log=lambda m: None)
        st = r2["result"].textures[0].stats
        result(st["seen"] > 0.3, "front only, fill mirror: seen %.0f%%, mirrored %.0f%%, filled %.0f%%"
               % (100 * st["seen"], 100 * st["mirrored"], 100 * st["filled"]))

        # the same character as a mesh with a picture of its own
        from core import synth
        glb = os.path.join(tmp, "test.glb")
        U = uv.copy()
        body = np.zeros(len(pos), dtype=bool)
        body[faces[part == 0].ravel()] = True
        atlas = Image.new("RGB", (512, 256))
        atlas.paste(Image.fromarray(texs[0]), (0, 0))
        atlas.paste(Image.fromarray(texs[1]).resize((256, 256), Image.NEAREST), (256, 0))
        U[:, 0] = np.where(body, uv[:, 0] * 0.5, 0.5 + uv[:, 0] * 0.5)
        synth.write_glb(glb, pos, U * np.array([512.0, 256.0]), faces, atlas)
        msub = MD.load(glb, size=256)
        result(msub.facing == "-y" and msub.slots[0].own is not None, "the .glb loads facing %s with its own picture" % msub.facing)
        mknown = [np.asarray(atlas.resize((256, 256), Image.LANCZOS))]
        pics_m = []
        for side, (a, s, th, tx, ty) in truth.items():
            rgb, _ = TM.render_unlit(msub, [np.asarray(atlas)], a, s, th, tx, ty, 640, 600, seed=5)
            p = os.path.join(tmp, "mesh_picture_%s.png" % side)
            Image.fromarray(rgb).save(p)
            pics_m.append((p, side))
        r3 = cli.make(glb, pics_m, os.path.join(tmp, "out_mesh"), size=256, even_light=False, check_pictures=False, log=lambda m: None)
        _compare(msub, r3["result"], mknown, say, result, "glb")

        if extra_model:
            esub = MD.load(extra_model)
            eknown = [s.own for s in esub.slots]
            H = esub.height
            epics = []
            # pictures big enough to hold the textures' detail (the model 1300 pixels tall): a smaller picture blurs the texture,
            # which is a limit of the picture, not of the program
            for side, a in (("front", 0.0), ("back", 180.0)):
                s = 1300.0 / H
                rgb, _ = TM.render_unlit(esub, eknown, a, s, 1.5 if a == 0 else -1.0, 560.0, 1390.0, 1100, 1500, bg=(200, 200, 205))
                p = os.path.join(tmp, "model_picture_%s.png" % side)
                Image.fromarray(rgb).save(p)
                epics.append((p, side))
            r4 = cli.make(extra_model, epics, os.path.join(tmp, "out_model"), even_light=False, log=quiet)
            _compare(esub, r4["result"], eknown, say, result, os.path.basename(extra_model))

        if window:
            try:
                import tkinter as tk

                from ui.app import App
                root = tk.Tk()
                root.withdraw()
                app = App(root)
                app.sub = sub
                app.refresh(frame=True)
                root.update()
                result(True, "the window opens")
                root.destroy()
            except Exception as e:  # noqa: BLE001
                result(False, "the window failed: %s" % e)
    finally:
        if not keep and not work:
            shutil.rmtree(tmp, ignore_errors=True)
        elif keep or work:
            say("files kept in %s" % tmp)
    say("selftest took %.0f s" % (time.time() - t_all))
    say("result: " + ("OK" if good else "FAILED"))
    return good
