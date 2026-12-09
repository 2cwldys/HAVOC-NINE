"""The program's own test: reads every model format, round trips every bundled donor, builds a test weapon on every donor family as
v_, p_ and w_, checks each file read back, draws one and runs the command line once.  run(print) returns 0 when all pass. ASCII only."""
from __future__ import annotations

import os
import struct
import tempfile
import time

import numpy as np
from PIL import Image

from . import export, job as J, mdl_parts as MP, render as R, synth, verify
from .build import Options, build_variant
from .donor import Donor, bundled_families
from .importers import load_model
from .mdl_read import Mdl
from .weapon import Placement, Weapon


def _stl(path):
    pos, uv, faces = synth.build()
    with open(path, "wb") as f:
        f.write(b"\0" * 80 + struct.pack("<I", len(faces)))
        for t in faces:
            f.write(struct.pack("<12fH", 0, 0, 0, *[x for i in t for x in pos[i]], 0))


def _ply(path):
    pos, uv, faces = synth.build()
    head = ("ply\nformat ascii 1.0\nelement vertex %d\nproperty float x\nproperty float y\nproperty float z\nproperty float s\nproperty float t\n"
            "element face %d\nproperty list uchar int vertex_indices\nend_header\n" % (len(pos), len(faces)))
    with open(path, "w") as f:
        f.write(head)
        for p, u in zip(pos, uv):
            f.write("%g %g %g %g %g\n" % (p[0], p[1], p[2], u[0], u[1]))
        for t in faces:
            f.write("3 %d %d %d\n" % tuple(t))


def run(log=print) -> int:
    t0 = time.time()
    fails = []

    def step(name, ok, extra=""):
        log("%-4s %s%s" % ("ok" if ok else "FAIL", name, (" -- " + extra) if extra else ""))
        if not ok:
            fails.append(name)

    tmp = tempfile.mkdtemp(prefix="h9wm-selftest-")
    obj = synth.write_obj(tmp)
    fbx = synth.write_fbx(tmp)
    _stl(os.path.join(tmp, "synth_rifle.stl"))
    _ply(os.path.join(tmp, "synth_rifle.ply"))
    ref = load_model(obj)
    for ext in (".obj", ".fbx", ".stl", ".ply"):
        try:
            m = load_model(os.path.join(tmp, "synth_rifle" + ext))
            same = abs(len(m.faces) - len(ref.faces)) <= 0 and np.allclose(np.ptp(m.pos, axis=0), np.ptp(ref.pos, axis=0), atol=0.02)
            step("reads %s" % ext, same, "%d triangles, %.1f long" % (len(m.faces), np.ptp(m.pos, axis=0).max()))
        except Exception as e:
            step("reads %s" % ext, False, str(e))
    fams = bundled_families(J.model_dir())
    step("bundled donors found", len(fams) >= 1, ", ".join(sorted(fams)))
    # donors round trip
    for fam, files in sorted(fams.items()):
        for k, p in sorted(files.items()):
            try:
                m = Mdl.load(p)
                parts = MP.read_parts(m)
                m2 = Mdl(MP.write_parts(m, parts))
                ok = m.geometry().triangle_count() == m2.geometry().triangle_count() and len(m.sequences) == len(m2.sequences)
                step("donor round trip %s_%s" % (k, fam), ok)
            except Exception as e:
                step("donor round trip %s_%s" % (k, fam), False, str(e))
    # a stock model as the weapon: its texture coordinates must come out as 0..1 of the packed picture (bake.py samples them so;
    # pixels here once drew the picture hundreds of times over), and its build must look like it
    for fam, files in sorted(fams.items())[:2]:
        k = "p" if "p" in files else sorted(files)[0]
        try:
            sm = load_model(files[k])
            inside = bool(len(sm.uv)) and float(sm.uv.min()) >= -1e-6 and float(sm.uv.max()) <= 1.0 + 1e-6
            step("a stock %s_%s as the weapon: texture coordinates 0..1" % (k, fam), inside,
                 "%.3f..%.3f" % (float(sm.uv.min()), float(sm.uv.max())) if len(sm.uv) else "no coordinates")
            from . import repair as RP
            ws = Weapon(files[k], name="stock")
            d = Donor(files[k])
            fit = ws.fit(d)
            rs = build_variant(d, ws, fit, Placement(), Options(kind=k, name="stock", target=900, texsize=128))
            q = RP.look(ws, d, fit, Placement(), rs)
            step("a stock %s_%s rebuilt looks like itself" % (k, fam), q["score"] < 0.25, "look score %.3f" % q["score"])
        except Exception as e:  # noqa: BLE001
            step("a stock %s_%s as the weapon" % (k, fam), False, str(e))
    # a picture given with the weapon replaces the file's own
    try:
        pic = os.path.join(tmp, "red.png")
        Image.new("RGB", (16, 16), (200, 20, 20)).save(pic)
        mp = load_model(obj, pic)
        px = np.asarray(mp.texture.convert("RGB"))
        step("a picture given with the weapon is used", px.shape[:2] == (16, 16) and int(px[..., 0].mean()) == 200)
    except Exception as e:  # noqa: BLE001
        step("a picture given with the weapon is used", False, str(e))
    # builds
    w = Weapon(obj, name="selftest")
    for fam, files in sorted(fams.items()):
        for k in "vpw":
            if k not in files:
                continue
            try:
                d = Donor(files[k])
                fit = w.fit(d)
                r = build_variant(d, w, fit, Placement(), Options(kind=k, name="selftest", target=900, texsize=64))
                res = verify.check(r.data, d, r)
                v = verify.verdict(res)
                m = Mdl(r.data)
                g = m.geometry()
                wd = m.pose(0, 0)
                pos, _ = m.world_vertices(g, wd)
                cam = R.fit_camera(pos, 90, 5, 30, 1.3)
                img = R.render([R.to_layer(m, g, wd)], cam, 160, 160, [t.rgb() for t in m.textures])
                lit = int((np.abs(img.astype(int) - np.array([21, 7, 27])).sum(2) > 12).sum())
                step("build %s_%s on %s" % (k, "selftest", d.name), v != "FAIL" and lit > 200,
                     "%s, %d triangles, %d pixels drawn" % (v, r.stats["tris"], lit))
            except Exception as e:
                step("build %s on %s" % (k, fam), False, str(e))
    # placement moves the muzzle
    if fams:
        fam = sorted(fams)[0]
        d = Donor(sorted(fams[fam].items())[0][1])
        fit = w.fit(d)
        a = w.muzzle_world(fit, Placement())
        b = w.muzzle_world(fit, Placement(flip_barrel=True))
        c = w.muzzle_world(fit, Placement(off=(3.0, 0, 0)))
        step("flip and move change the muzzle", np.linalg.norm(a - b) > 1.0 and abs(np.linalg.norm(c - a) - 3.0) < 1e-6)
    # the look check and the self-repair: a model cut far down must come back closer to the original
    if fams:
        from . import repair as RP
        fam = sorted(fams)[0]
        k = "w" if "w" in fams[fam] else sorted(fams[fam])[0]
        d = Donor(fams[fam][k])
        fit = w.fit(d)
        try:
            lines = []
            r0 = build_variant(d, w, fit, Placement(), Options(kind=k, name="selftest", target=24, texsize=16))
            q0 = RP.look(w, d, fit, Placement(), r0)
            r1, o1, q1, kept = RP.run(w, d, fit, Placement(), Options(kind=k, name="selftest", target=24, texsize=16), lines.append)
            step("look check and self-repair", q1["score"] < q0["score"] and bool(kept) and verify.verdict(verify.check(r1.data, d, r1)) != "FAIL",
                 "score %.3f to %.3f, kept: %s" % (q0["score"], q1["score"], ", ".join(kept) or "nothing"))
        except Exception as e:
            step("look check and self-repair", False, str(e))
    # the job process: the window's load and build run in a separate process
    if fams:
        import threading

        from . import procjob as PJ
        box, ev = {}, threading.Event()

        def on(m):
            if m[0] != "log":
                box["m"] = m
                ev.set()

        PJ.start("core.jobs", "load", (obj, None, "proc"), on)
        ev.wait(300)
        m = box.get("m", ("error", "no answer", ""))
        step("a job in its own process", m[0] == "done" and len(m[1][1].faces) > 0, m[1] if m[0] != "done" else "")
    # command line
    if fams:
        from . import cli
        out = os.path.join(tmp, "out")
        fam = sorted(fams)[0]
        try:
            rc = cli.main(["make", obj, "--name", "cli", "--family", fam, "--out", out, "--tris", "v=900,p=500,w=500", "--texsize", "v=64,p=64,w=64",
                           "--place", "v:off=0.5,0,0"])
            made = [n for n in ("v_cli.mdl", "p_cli.mdl", "w_cli.mdl") if os.path.isfile(os.path.join(out, "cli", n))]
            step("command line make", rc == 0 and len(made) == 3 and os.path.isfile(os.path.join(out, "cli", "cli.h9wm.json")), ", ".join(made))
        except SystemExit as e:
            step("command line make", False, str(e))
    # the MCP server: initialize, the tool list, and a load and render through the protocol, all in memory
    if fams:
        try:
            import base64
            import io
            import json

            from . import mcp as M
            from . import mcp_protocol as PR
            from .session import Session
            sess = Session(os.path.join(tmp, "mcp"), [], None)
            fam = sorted(fams)[0]
            msgs = [{"method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "tools/list"},
                    {"method": "tools/call", "params": {"name": "load", "arguments": {"weapon": obj, "family": fam, "name": "viaai"}}},
                    {"method": "tools/call", "params": {"name": "render", "arguments": {"variant": "v", "size": [240, 160]}}},
                    {"method": "tools/call", "params": {"name": "render", "arguments": {"variant": "x"}}}]
            wire = "".join(json.dumps({"jsonrpc": "2.0", "id": i + 1, **m}) + "\n" for i, m in enumerate(msgs)).encode()
            out = io.BytesIO()
            PR.serve(M.tools(sess), {"name": "t", "version": "0"}, "", io.BytesIO(wire), out, lambda m: None)
            ans = [json.loads(x) for x in out.getvalue().decode().splitlines()]
            names = [t["name"] for t in ans[1]["result"]["tools"]]
            img = [c for c in ans[3]["result"]["content"] if c["type"] == "image"]
            step("MCP server: tools, a load and a picture", len(ans) == len(msgs) and {"load", "place", "hands", "render", "save"} <= set(names)
                 and bool(img) and base64.b64decode(img[0]["data"])[:4] == b"\x89PNG", "%d tools" % len(names))
            step("MCP server: a wrong request is an error result", ans[4]["result"].get("isError") is True)
        except Exception as e:  # noqa: BLE001
            step("MCP server", False, str(e))
    log("%s in %.1f s" % ("all passed" if not fails else "FAILED: " + ", ".join(fails), time.time() - t0))
    return 1 if fails else 0
