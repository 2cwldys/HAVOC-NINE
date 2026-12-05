"""Path B: the model as sources (SMD and QC) and a second build of it by the bundled studiomdl.

write_sources   <name>_ref.smd (the new mesh on the donor skeleton), one animation SMD per donor sequence and blend,
                <name>.qc with the donor hitboxes, attachments, bone controllers and sequence settings.
compile_b       runs studiomdl on that QC and keeps the result as <name>_studiomdl.mdl.

The donor animations are read back out of its .mdl (decompiled): the file stores them as run length coded channels, the SMD wants a
pose per frame, and studiomdl takes straight line motion (LX, LY, LZ) out of the root bone, so it is put back here.
ASCII only.
"""
from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent.parent

CONTROL_NAMES = {0x0001: "X", 0x0002: "Y", 0x0004: "Z", 0x0008: "XR", 0x0010: "YR", 0x0020: "ZR"}
MOTION_NAMES = [(0x0040, "LX"), (0x0080, "LY"), (0x0100, "LZ"), (0x0200, "AX"), (0x0400, "AY"), (0x0800, "AZ"),
                (0x1000, "AXR"), (0x2000, "AYR"), (0x4000, "AZR")]
STUDIO_LOOPING = 1
V_FLIP = True           # a test compile showed the SMD v runs bottom up, the engine t runs top down


def _safe(name: str, used: set) -> str:
    s = re.sub(r"[^A-Za-z0-9_]+", "_", name).strip("_") or "seq"
    base, k = s, 2
    while s.lower() in used:
        s = "%s_%d" % (base, k)
        k += 1
    used.add(s.lower())
    return s


def _nodes(donor) -> list:
    return ["%d \"%s\" %d" % (i, b.name, b.parent) for i, b in enumerate(donor.bones)]


def bone_plan(st, donor):
    """(used, anchors, kept): bones the mesh uses; bones the QC needs (attachments, controllers) that the mesh does not reach, which get a
    point sized anchor triangle so studiomdl keeps them; and every bone the compiled model will have (those and all their parents)."""
    used = set(int(b) for b in np.unique(st.skinned.bone))
    need = [a["bone"] for a in donor.attachments] + [c["bone"] for c in donor.controllers]
    anchors = sorted(set(b for b in need if b not in used))
    kept = set(used) | set(anchors)
    for b in list(kept):
        p = donor.bones[b].parent
        while p >= 0 and p not in kept:
            kept.add(p)
            p = donor.bones[p].parent
    return used, anchors, kept


def write_ref_smd(path: Path, st, donor, tex_name: str):
    sk = st.skinned
    th, tw = st.tex_pixels.shape
    L = ["version 1", "nodes"] + _nodes(donor) + ["end", "skeleton", "time 0"]
    for i, b in enumerate(donor.bones):
        v = b.value
        L.append("%d %.6f %.6f %.6f %.6f %.6f %.6f" % (i, v[0], v[1], v[2], v[3], v[4], v[5]))
    L += ["end", "triangles"]
    uv = sk.uv
    s = np.clip(np.round(uv[:, 0] * tw), 0, tw - 1) / max(1, tw - 1)
    t = np.clip(np.round(uv[:, 1] * th), 0, th - 1) / max(1, th - 1)
    if V_FLIP:
        t = 1.0 - t
    for tri in sk.faces:
        if tri[0] == tri[1] or tri[1] == tri[2] or tri[0] == tri[2]:
            continue
        L.append(tex_name)
        for k in tri:
            p, n = sk.pos[k], sk.nrm[k]
            L.append("%d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f" % (int(sk.bone[k]), p[0], p[1], p[2], n[0], n[1], n[2], s[k], t[k]))
    rest = donor.rest_world()
    for b in bone_plan(st, donor)[1]:
        o = rest[b][:, 3]
        L.append(tex_name)
        for d in ((0.0, 0.0, 0.0), (0.01, 0.0, 0.0), (0.0, 0.01, 0.0)):
            L.append("%d %.5f %.5f %.5f 0 0 1 0 0" % (b, o[0] + d[0], o[1] + d[1], o[2] + d[2]))
    L.append("end")
    path.write_text("\n".join(L) + "\n", encoding="ascii")


def write_anim_smd(path: Path, donor, seq: int, blend: int):
    s = donor.sequences[seq]
    raw = donor.raw_animation(seq)[blend].copy()          # (frames, nb, 6)
    nf = raw.shape[0]
    mt = s["motiontype"]
    lm = s["linearmovement"]
    if nf > 1 and mt & 0x01C0:
        for fr in range(nf):
            add = lm * (fr / (nf - 1.0))
            for ax, bit in enumerate((0x0040, 0x0080, 0x0100)):
                if not mt & bit:
                    add[ax] = 0.0
            for bi, b in enumerate(donor.bones):
                if b.parent < 0:
                    raw[fr, bi, :3] += add
    L = ["version 1", "nodes"] + _nodes(donor) + ["end", "skeleton"]
    for fr in range(nf):
        L.append("time %d" % fr)
        for bi in range(raw.shape[1]):
            v = raw[fr, bi]
            L.append("%d %.6f %.6f %.6f %.6f %.6f %.6f" % (bi, v[0], v[1], v[2], v[3], v[4], v[5]))
    L.append("end")
    path.write_text("\n".join(L) + "\n", encoding="ascii")


def write_qc(path: Path, donor, name: str, seq_files: list, kept=None):
    L = ["// written by H9 Playermodel Maker; the skeleton, hitboxes, attachments and sequences are the donor ones",
         "$modelname \"%s.mdl\"" % name, "$cd \".\"", "$cdtexture \".\"", "$origin 0 0 0 -90", "$scale 1.0", "$flags %d" % donor.h["flags"]]
    e = donor.eyeposition
    L.append("$eyeposition %g %g %g" % (e[0], e[1], e[2]))
    if np.any(donor.hull_min) or np.any(donor.hull_max):
        L.append("$cbox %g %g %g %g %g %g" % (*donor.hull_min, *donor.hull_max))
    if np.any(donor.bb_min) or np.any(donor.bb_max):
        L.append("$bbox %g %g %g %g %g %g" % (*donor.bb_min, *donor.bb_max))
    L.append("$body \"studio\" \"%s_ref\"" % name)
    for c in donor.controllers:
        ty = c["type"] & 0x3F
        L.append("$controller %d \"%s\" %s %g %g" % (c["index"], donor.bones[c["bone"]].name, CONTROL_NAMES.get(ty, "XR"), c["start"], c["end"]))
    for i, a in enumerate(donor.attachments):
        L.append("$attachment %d \"%s\" %g %g %g" % (i, donor.bones[a["bone"]].name, a["org"][0], a["org"][1], a["org"][2]))
    for h in donor.hitboxes:
        if kept is not None and h["bone"] not in kept:
            continue
        L.append("$hbox %d \"%s\" %g %g %g %g %g %g" % (h["group"], donor.bones[h["bone"]].name, *h["min"], *h["max"]))
    for si, files in seq_files:
        s = donor.sequences[si]
        parts = ["$sequence \"%s\" {" % s["label"]]
        parts += ["\"%s\"" % f for f in files]
        parts.append("fps %g" % s["fps"])
        if s["flags"] & STUDIO_LOOPING:
            parts.append("loop")
        for bit, nm in MOTION_NAMES:
            if s["motiontype"] & bit:
                parts.append(nm)
        if len(files) > 1:
            parts.append("blend %s %g %g" % (CONTROL_NAMES.get(s["blendtype"][0] & 0x3F, "XR"), s["blendstart"][0], s["blendend"][0]))
        if s["entrynode"] or s["exitnode"]:
            parts.append("transition %d %d" % (s["entrynode"], s["exitnode"]))
        for ev in s["events"]:
            parts.append("event %d %d \"%s\"" % (ev["event"], ev["frame"], ev["options"]) if ev["options"] else "event %d %d" % (ev["event"], ev["frame"]))
        parts.append("}")
        L.append(" ".join(parts))
    path.write_text("\n".join(L) + "\n", encoding="ascii")


def write_sources(st, donor, out: Path, name: str, log=print) -> Path:
    from core import texture as T
    src = Path(out) / "src"
    anim = src / "anims"
    anim.mkdir(parents=True, exist_ok=True)
    tex = name + ".bmp"
    (src / tex).write_bytes(T.bmp_bytes(st.tex_pixels, st.tex_palette))
    write_ref_smd(src / (name + "_ref.smd"), st, donor, tex)
    used, seq_files = set(), []
    for si, s in enumerate(donor.sequences):
        if s["seqgroup"] != 0:
            log("note: sequence %s lives in another file and is left out" % s["label"])
            continue
        base = _safe(s["label"], used)
        files = []
        for bl in range(s["numblends"]):
            fn = base if s["numblends"] == 1 else "%s_b%d" % (base, bl)
            write_anim_smd(anim / (fn + ".smd"), donor, si, bl)
            files.append("anims/" + fn)
        seq_files.append((si, files))
    used, anchors, kept = bone_plan(st, donor)
    write_qc(src / (name + ".qc"), donor, name, seq_files, kept)
    dropped = sum(1 for h in donor.hitboxes if h["bone"] not in kept)
    if anchors or dropped:
        log("note: %d bones carry only an attachment or controller (anchored), %d hitboxes on bones the mesh does not reach are left out"
            % (len(anchors), dropped))
    log("sources: %s_ref.smd, %d animation sets, %s.qc in %s" % (name, len(seq_files), name, src))
    return src


def find_studiomdl() -> Path | None:
    cands = [HERE / "bin" / "studiomdl.exe", HERE / "bin" / "studiomdl"]
    base = getattr(sys, "_MEIPASS", None)
    if base:
        cands += [Path(base) / "bin" / "studiomdl.exe", Path(base) / "bin" / "studiomdl"]
    for c in cands:
        if c.exists():
            return c
    w = shutil.which("studiomdl")
    return Path(w) if w else None


def compile_b(out: Path, name: str, log=print) -> Path | None:
    exe = find_studiomdl()
    if exe is None:
        log("note: studiomdl is not bundled in this build, path B was not compiled")
        return None
    src = Path(out) / "src"
    flags = 0x08000000 if os.name == "nt" else 0
    r = subprocess.run([str(exe), name + ".qc"], cwd=str(src), capture_output=True, text=True, timeout=600, creationflags=flags)
    txt = (r.stdout or "") + (r.stderr or "")
    (src / "studiomdl.log").write_text(txt, encoding="ascii", errors="replace")
    mdl = src / (name + ".mdl")
    if r.returncode != 0 or not mdl.exists():
        tail = "\n".join(txt.strip().splitlines()[-6:])
        raise RuntimeError("studiomdl failed:\n" + tail)
    dst = Path(out) / (name + "_studiomdl.mdl")
    shutil.move(str(mdl), str(dst))
    log("studiomdl built %s (%d bytes)" % (dst.name, dst.stat().st_size))
    return dst
