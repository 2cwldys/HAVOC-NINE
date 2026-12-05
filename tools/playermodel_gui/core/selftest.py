"""The self test: what proves a built copy works, as opposed to --check which only says the imports resolved.

It makes a playermodel from a made-up Meshy-style character (core/synth.py) on the bundled donor, reads the written file back and checks it,
builds the same model a second way with the bundled studiomdl and checks the two agree on all 171 sequences, installs into a scratch game
folder, paints a model made through the MCP server from pictures of the character (texture_from_pictures, through the H9 BMP Generator
when it is found) and checks it against those pictures, and opens the window once (hidden) to prove tkinter and the viewer came along.
ASCII only.
"""
from __future__ import annotations

import os
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))


def _ortho(pos, uv, faces, tex, side: str, w: int = 600, h: int = 800, bg=(70, 120, 190)):
    """The test character drawn from the front or the back without perspective or light, its picture's colours on a flat backdrop:
    what an image generator's picture of it would show. uv in picture pixels."""
    import numpy as np

    from core import render as R
    P = np.asarray(pos, dtype=np.float64)
    sgn = 1.0 if side == "front" else -1.0
    x, d, z = sgn * P[:, 0], sgn * P[:, 1], P[:, 2]
    k = 0.85 * h / max(float(z.max() - z.min()), 1e-6)
    sx = (x - 0.5 * (x.max() + x.min())) * k + 0.5 * w
    sy = (z.max() - z) * k + 0.075 * h
    F = np.asarray(faces)
    tri, bary, _ = R.rasterize(sx[F], sy[F], (d - d.min() + 1000.0)[F], w, h, False)
    out = np.empty((h, w, 3))
    out[:] = bg
    m = tri >= 0
    uvp = np.einsum("pk,pkc->pc", bary[m].astype(np.float64), np.asarray(uv, dtype=np.float64)[F][tri[m]])
    th, tw = tex.shape[:2]
    out[m] = tex[np.clip(uvp[:, 1].astype(np.int64), 0, th - 1), np.clip(uvp[:, 0].astype(np.int64), 0, tw - 1)]
    return out.astype(np.uint8)


def run(say=print, window: bool = True) -> bool:
    from core import build as B
    from core import export as X
    from core import synth
    from core import verify as V
    from core.mdl_read import Mdl

    good = True

    def result(ok, msg):
        nonlocal good
        good &= bool(ok)
        say(("ok    " if ok else "FAIL  ") + msg)

    donor_path = HERE / "model" / "gordon.mdl"
    result(donor_path.is_file(), "bundled donor %s" % donor_path)
    if not donor_path.is_file():
        return False
    donor = Mdl.load(str(donor_path))
    result(donor.nbones == 34 and len(donor.sequences) == 171, "donor: %d bones, %d sequences" % (donor.nbones, len(donor.sequences)))

    tmp = Path(tempfile.mkdtemp(prefix="h9pm-selftest-"))
    try:
        pos, uv, faces, img = synth.make_character(0.8, 512)
        char_img = img
        glb = tmp / "character.glb"
        synth.write_glb(str(glb), pos, uv, faces, img)
        import numpy as np
        from core import meshy_io
        fbx = tmp / "character.fbx"
        synth.write_fbx(str(fbx), pos, uv, faces, img)
        ref, fm = meshy_io.load(str(glb)), meshy_io.load(str(fbx))
        same = (len(fm.faces) == len(ref.faces) and np.allclose(np.ptp(fm.pos, axis=0), np.ptp(ref.pos, axis=0), atol=0.02)
                and np.allclose(fm.pos.min(axis=0), ref.pos.min(axis=0), atol=0.02) and fm.texture is not None
                and fm.texture.size == ref.texture.size)
        result(same, "reads .fbx like the .glb: %d triangles, %.1f tall, picture %s" % (len(fm.faces), np.ptp(fm.pos[:, 2]),
                                                                                       "found" if fm.texture is not None else "MISSING"))
        t0 = time.time()
        st = B.make(str(glb), donor, B.Options(name="selftest", target_tris=2400), None, lambda m: say("      " + m))
        result(st.mdl_bytes is not None, "made a playermodel in %.1f s" % (time.time() - t0))
        written_on = st.out_donor or st.donor      # with keep_shape the donor skeleton is fitted to the model first
        for ok, msg in V.check_file(st.mdl_bytes, written_on, len(st.mesh.tris)):
            result(ok, msg)
        rep, rep_d = V.stretch_report(Mdl(st.mdl_bytes), seqs=range(0, 171, 6)), V.stretch_report(donor, seqs=range(0, 171, 6))
        result(rep["worst"] < rep_d["worst"], "stretch worst %.1f units, the donor itself %.1f" % (rep["worst"], rep_d["worst"]))

        from core import export_smd as S
        have_b = S.find_studiomdl() is not None
        result(have_b, "studiomdl is bundled")
        out = X.save_all(st, donor, tmp / "out", "selftest", have_b, True, lambda m: say("      " + m))
        names = {p.name for p in Path(out).iterdir()}
        result({"selftest.mdl", "selftest.bmp", "credits.txt"} <= names, "saved: " + ", ".join(sorted(names)))
        if have_b:
            result("selftest_studiomdl.mdl" in names, "studiomdl built its copy")
            if "selftest_studiomdl.mdl" in names:
                for ok, msg in V.compare_builds(Mdl(st.mdl_bytes), Mdl.load(str(Path(out) / "selftest_studiomdl.mdl")), written_on):
                    result(ok, "both builds agree: " + msg)

        game = tmp / "game" / "ts"
        (game / "models").mkdir(parents=True)
        d = X.install(st, game, "selftest")
        result((d / "selftest.mdl").is_file() and (d / "selftest.bmp").is_file(), "installed into %s" % d)

        # a borrowed stance: a source model whose standard_idle has the right upper arm turned a little more
        import struct

        import numpy as np

        from core import stance as ST
        a = donor.raw_animation(1).copy()
        arm = donor.bone_index("Bip01 DX Braccio superiore")
        a[:, :, arm, 4] += 0.2
        block = ST._encode_sequence(np.array([x.value for x in donor.bones]), np.array([x.scale for x in donor.bones]), a)
        raw = bytearray(donor.data)
        struct.pack_into("<i", raw, donor.h["seqindex"] + ST.SEQ_SIZE * 1 + 124, len(raw))
        source = Mdl(bytes(raw) + block)
        borrowed = ST.apply(donor, source, ["standard_idle"], "arms", lambda m: say("      " + m))
        for ok, msg in ST.check(donor, source, borrowed):
            result(ok, msg)
        moved = np.abs(borrowed.pose(1, 0) - donor.pose(1, 0)).max()
        same = np.abs(borrowed.pose(2, 0) - donor.pose(2, 0)).max()
        result(moved > 0.5 and same < 0.01, "the borrowed sequence moved (%.1f units) and the others did not (%.4f)" % (moved, same))
        st2 = B.make(str(glb), borrowed, B.Options(name="stance", target_tris=1200), None, lambda m: None)
        written2 = st2.out_donor or st2.donor
        for ok, msg in V.check_file(st2.mdl_bytes, written2, len(st2.mesh.tris)):
            result(ok, "with a borrowed stance: " + msg)
        back = Mdl(st2.mdl_bytes)
        turn = np.abs(written2.raw_animation(1)[..., 3:] - borrowed.raw_animation(1)[..., 3:]).max()
        result(turn < 1e-3 and np.abs(back.pose(1, 0) - written2.pose(1, 0)).max() < 1e-3,
               "the written model plays the borrowed stance (turns off by %.5f)" % turn)

        # the MCP server: initialize, the tool list, and a load, make and render through the protocol, all in memory
        import base64
        import io
        import json

        from core import mcp as M
        from core import mcp_protocol as PR
        from core.session import Session
        sess = Session(os.path.join(str(tmp), "mcp"))
        msgs = [{"method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "tools/list"},
                {"method": "tools/call", "params": {"name": "load", "arguments": {"model": str(glb), "name": "viaai"}}},
                {"method": "tools/call", "params": {"name": "make", "arguments": {"triangles": 1200}}},
                {"method": "tools/call", "params": {"name": "render", "arguments": {"view": "compare", "size": [300, 200]}}},
                {"method": "tools/call", "params": {"name": "render", "arguments": {"view": "nonsense"}}}]
        wire = "".join(json.dumps({"jsonrpc": "2.0", "id": i + 1, **m}) + "\n" for i, m in enumerate(msgs)).encode()
        out = io.BytesIO()
        PR.serve(M.tools(sess), {"name": "t", "version": "0"}, "", io.BytesIO(wire), out, lambda m: None)
        ans = [json.loads(x) for x in out.getvalue().decode().splitlines()]
        names = [t["name"] for t in ans[1]["result"]["tools"]]
        result(len(ans) == len(msgs) and {"load", "make", "render", "check", "save"} <= set(names), "the MCP server answers and lists %d tools" % len(names))
        img = [c for c in ans[4]["result"]["content"] if c["type"] == "image"]
        result(bool(img) and base64.b64decode(img[0]["data"])[:4] == b"\x89PNG", "a picture comes back through the protocol" + (
            "" if img else ": " + json.dumps(ans[4])[:400] + " / make: " + json.dumps(ans[3])[:400]))
        result(ans[5]["result"].get("isError") is True, "a wrong request is an error result, not a crash")

        # texture from pictures: the test character drawn from the front and the back (as an image generator's pictures of it
        # would be), painted onto the model made through the MCP server above, checked against those pictures, self-repaired
        from PIL import Image

        from core import pictures as PI
        if PI.bmpgen_command() is None:
            say("note  the H9 BMP Generator was not found (H9BMPGEN or tools\\bmp_generator): texture from pictures not tested")
        else:
            tex = np.asarray(char_img.convert("RGB"))
            sides = {}
            for side in ("front", "back"):
                p = tmp / ("picture_%s.png" % side)
                Image.fromarray(_ortho(pos, uv, faces, tex, side)).save(p)
                sides[side] = str(p)
            before = sess.sc.stage.tex_pixels.copy()
            msgs = [{"method": "initialize", "params": {"protocolVersion": "2025-06-18"}},
                    {"method": "tools/call", "params": {"name": "texture_from_pictures", "arguments": sides}}]
            wire = "".join(json.dumps({"jsonrpc": "2.0", "id": i + 1, **m}) + "\n" for i, m in enumerate(msgs)).encode()
            out = io.BytesIO()
            t0 = time.time()
            PR.serve(M.tools(sess), {"name": "t", "version": "0"}, "", io.BytesIO(wire), out, lambda m: None)
            took = time.time() - t0
            ans = [json.loads(x) for x in out.getvalue().decode().splitlines()]
            res = ans[-1].get("result") or {}
            text = " ".join(c.get("text", "") for c in res.get("content", []) if c.get("type") == "text")
            qa = sess.sc.stage.qa or {}
            nums = [qa[p][k] for p in ("head", "body") for k in ("colour", "bad", "silhouette")] if "head" in qa else []
            good_nums = len(nums) == 6 and all(np.isfinite(v) and v >= 0 for v in nums) and qa.get("against") == "pictures"
            result(not res.get("isError") and good_nums and "look against the pictures" in text,
                   "texture from pictures through the MCP server in %.0f s: %s" % (took, PI.summary(qa) if good_nums else text[-600:]))
            for line in text.splitlines():
                if line.startswith(("fit ", "kept", "self-repair", "  bmpgen: self-repair")):
                    say("      " + line)
            changed = float((sess.sc.stage.tex_pixels != before).mean()) if sess.sc.stage.tex_pixels.shape == before.shape else 1.0
            back = Mdl(sess.sc.stage.mdl_bytes)
            same_tex = np.array_equal(back.textures[0].rgb(), sess.sc.stage.tex_palette[sess.sc.stage.tex_pixels])
            result(changed > 0.05 and same_tex, "the painted picture is in the written model (%.0f%% of its texels changed)" % (100 * changed))
            for ok, msg in V.check_file(sess.sc.stage.mdl_bytes, sess.sc.stage.out_donor or sess.sc.stage.donor, len(sess.sc.stage.mesh.tris)):
                result(ok, "painted from pictures: " + msg)

        if window:
            try:
                import tkinter as tk

                from ui.app import App
                root = tk.Tk()
                root.withdraw()
                app = App(root)
                root.update()
                result(app.donor is not None, "the window opens with the donor loaded")
                root.destroy()
            except Exception as e:  # noqa: BLE001
                result(False, "the window failed: %s" % e)
    finally:
        import shutil
        shutil.rmtree(tmp, ignore_errors=True)
    say("result: " + ("OK" if good else "FAILED"))
    return good
