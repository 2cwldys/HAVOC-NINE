"""Borrowed stance: takes chosen sequences (the idles, say) from a second player model and puts them into the donor.

Both models must use the Specialists skeleton names. A bone is borrowed by name: its local position and rotation in every frame of
the chosen sequence come from the source model; every other bone keeps the donor's own animation. Bones the source does not have
(a model without fingers) keep the donor's.

  scope "arms"   only the shoulder, arm and hand bones are borrowed; the legs, the back and the timing stay the donor's
  scope "body"   every bone both models share is borrowed, and the sequence takes the source's frame count and speed

The new animation data is appended to the end of the donor's bytes and the sequence table points at it (the old data is left in
place, unused). mdl_write moves the appended block when it writes the finished model. The result is an Mdl like any other, so the
previewer, the checks and the SMD export all see the borrowed stance with no special case; its `extra` field tells the writer what to
move and its `stance` field says what was done.
ASCII only.
"""
from __future__ import annotations

import re
import struct

import numpy as np

from core.mdl_read import Mdl

ARM = re.compile(r"clavicola|braccio|avambraccio|mano$", re.I)
FINGER = re.compile(r"dito", re.I)
LOOPING = 1                    # STUDIO_LOOPING in the sequence flags
SEQ_SIZE = 176
EVENT_SIZE = 76


def arm_bone(name: str) -> bool:
    return bool(ARM.search(name)) and not FINGER.search(name)


def choose(target: Mdl, source: Mdl, which="idle") -> list:
    """[(target index, source index)] of the sequences to borrow. which: 'idle', 'all', or a list of labels / indices of the donor."""
    src_by_label = {}
    for i, s in enumerate(source.sequences):
        src_by_label.setdefault(s["label"], i)
    if which == "all":
        want = list(range(len(target.sequences)))
    elif which == "idle":
        want = [i for i, s in enumerate(target.sequences) if "idle" in s["label"].lower()]
    else:
        want = []
        for w in which:
            if isinstance(w, int) or str(w).isdigit():
                want.append(int(w))
            else:
                want += [i for i, s in enumerate(target.sequences) if s["label"] == str(w)]
    return [(i, src_by_label[target.sequences[i]["label"]]) for i in want if target.sequences[i]["label"] in src_by_label]


def _resample(a: np.ndarray, nf: int, loop: bool) -> np.ndarray:
    """a (blends, frames, ...) to nf frames by linear interpolation along the sequence."""
    nfs = a.shape[1]
    if nfs == nf:
        return a
    if nfs == 1:
        return np.repeat(a, nf, axis=1)
    t = np.arange(nf) * (nfs / nf if loop else (nfs - 1) / max(1, nf - 1))
    f0 = np.floor(t).astype(int)
    k = (t - f0).reshape((1, nf) + (1,) * (a.ndim - 2))
    f0 %= nfs
    f1 = (f0 + 1) % nfs if loop else np.minimum(f0 + 1, nfs - 1)
    return a[:, f0] * (1 - k) + a[:, f1] * k


def _encode_channel(vals: np.ndarray) -> bytes:
    """Raw int16 values of one channel over all frames as the engine's run length blocks (255 frames at most per block)."""
    out = bytearray()
    n_all = len(vals)
    f = 0
    while f < n_all:
        n = min(255, n_all - f)
        run = vals[f:f + n]
        valid = n
        while valid > 1 and run[valid - 1] == run[valid - 2]:
            valid -= 1
        out += struct.pack("<BB", valid, n)
        out += np.asarray(run[:valid], dtype="<i2").tobytes()
        f += n
    return bytes(out)


def _encode_sequence(value: np.ndarray, scale: np.ndarray, absolute: np.ndarray):
    """absolute (blends, frames, nbones, 6) local values to the animation block of a sequence (value and scale are the bones' (nb, 6)
    arrays), or None when an offset would overflow."""
    nbl, nf, nb, _ = absolute.shape
    table = bytearray(12 * nbl * nb)
    data = bytearray()
    for bl in range(nbl):
        for i in range(nb):
            spos = (bl * nb + i) * 12
            for j in range(6):
                if scale[i, j] == 0:
                    continue
                raw = np.clip(np.round((absolute[bl, :, i, j] - value[i, j]) / scale[i, j]), -32768, 32767).astype(np.int64)
                if not raw.any():
                    continue
                off = len(table) + len(data) - spos
                if off > 65535:
                    return None
                struct.pack_into("<H", table, spos + 2 * j, off)
                data += _encode_channel(raw)
    return bytes(table + data)


def apply(target: Mdl, source: Mdl, which="idle", scope: str = "arms", log=print) -> Mdl:
    """The donor with the chosen sequences' animation taken from `source`. See the module text."""
    if scope not in ("arms", "body"):
        raise ValueError("scope is 'arms' or 'body'")
    names = {b.name: i for i, b in enumerate(source.bones)}
    link = {i: names[b.name] for i, b in enumerate(target.bones) if b.name in names}
    if not link:
        raise ValueError("no bone has the same name in both models: the stance cannot be borrowed")
    copy = {i for i in link if scope == "body" or arm_bone(target.bones[i].name)}
    if not copy:
        raise ValueError("no arm bones are shared by both models")
    pairs = choose(target, source, which)
    data = bytearray(target.data)
    base = len(data)
    value = np.array([b.value for b in target.bones])
    scale = np.array([b.scale for b in target.bones])
    planned, skipped = [], []
    for ti, si in pairs:
        st, ss = target.sequences[ti], source.sequences[si]
        label = st["label"]
        if st["seqgroup"] or ss["seqgroup"]:
            skipped.append((label, "lives in another file"))
            continue
        if st["numblends"] != ss["numblends"]:
            skipped.append((label, "%d blends against %d" % (st["numblends"], ss["numblends"])))
            continue
        take_source = scope == "body"
        nf = ss["numframes"] if take_source else st["numframes"]
        fps = ss["fps"] if take_source else st["fps"]
        out = _resample(target.raw_animation(ti), nf, bool(st["flags"] & LOOPING)).copy()
        a_s = _resample(source.raw_animation(si), nf, bool(ss["flags"] & LOOPING))
        for i in copy:
            out[:, :, i] = a_s[:, :, link[i]]
        planned.append((ti, label, nf, fps, out))
    # the file keeps one scale per bone channel; a borrowed pose can need more range than the donor's own animations did
    widened = {}
    for ti, label, nf, fps, out in planned:
        dev = np.abs(out - value[None, None]).max(axis=(0, 1))
        need = dev / 32000.0
        for i, j in zip(*np.nonzero((need > scale) & (scale > 0))):
            widened[(int(i), int(j))] = max(widened.get((int(i), int(j)), 0.0), float(need[i, j]))
    new_scale = scale.copy()
    for (i, j), v in widened.items():
        new_scale[i, j] = v
        struct.pack_into("<f", data, target.h["boneindex"] + 112 * i + 88 + 4 * j, float(v))
    reencode = []
    if widened:
        did = {t for t, *_ in planned}
        nb = len(target.bones)
        for ti, s_ in enumerate(target.sequences):
            if ti in did or s_["seqgroup"]:
                continue
            ai = s_["animindex"]
            used = any(struct.unpack_from("<H", target.data, ai + (bl * nb + i) * 12 + 2 * j)[0]
                       for bl in range(s_["numblends"]) for (i, j) in widened)
            if used:
                reencode.append(ti)
    blob = bytearray()
    fields, done = [], []

    def put(ti, nf_, fps_, block):
        while len(blob) % 4:
            blob.extend(b"\x00")
        start = base + len(blob)
        blob.extend(block)
        o = target.h["seqindex"] + SEQ_SIZE * ti
        struct.pack_into("<f", data, o + 32, float(fps_))
        struct.pack_into("<i", data, o + 56, int(nf_))
        struct.pack_into("<i", data, o + 124, start)
        fields.append(o + 124)

    for ti, label, nf, fps, out in planned:
        block = _encode_sequence(value, new_scale, out)
        if block is None:
            skipped.append((label, "too long to encode"))
            continue
        put(ti, nf, fps, block)
        st = target.sequences[ti]
        ev = st["events"]
        if ev and nf != st["numframes"]:
            eo = struct.unpack_from("<i", data, target.h["seqindex"] + SEQ_SIZE * ti + 52)[0]
            for k in range(len(ev)):
                fr = struct.unpack_from("<i", data, eo + EVENT_SIZE * k)[0]
                struct.pack_into("<i", data, eo + EVENT_SIZE * k, min(fr, max(0, nf - 1)))
        done.append((ti, label, st["numframes"], nf))
    kept = []
    for ti in reencode:
        s_ = target.sequences[ti]
        block = _encode_sequence(value, new_scale, target.raw_animation(ti))
        if block is None:
            raise ValueError("%s cannot be re-encoded with the wider range" % s_["label"])
        put(ti, s_["numframes"], s_["fps"], block)
        kept.append(ti)
    m = Mdl(bytes(data + blob), target.path)
    m.extra = {"base": base, "blob": bytes(blob), "fields": fields}
    m.stance = {"source": getattr(source, "path", "") or "", "scope": scope, "sequences": done, "skipped": skipped,
                "widened": sorted(widened), "reencoded": kept}
    log("stance from %s (%s): %d sequences borrowed%s" % (m.stance["source"] or "a model", "arms only" if scope == "arms" else "whole body",
                                                         len(done), ", %d left alone" % len(skipped) if skipped else ""))
    for label, why in skipped:
        log("  left alone: %s (%s)" % (label, why))
    if widened:
        log("  %d bone channels needed a wider range; %d other sequences were re-encoded with it (same motion)" % (len(widened), len(kept)))
    return m


def parse_which(text) -> object:
    """'idle', 'all' or 'name,name,12' as the choice list apply() takes."""
    t = (text or "idle").strip()
    if t in ("idle", "all"):
        return t
    return [x.strip() for x in t.split(",") if x.strip()]


def borrow(donor: Mdl, source_path: str, which="idle", scope: str = "body", log=print) -> Mdl:
    """Loads a source model and borrows its stance into the donor, then reads it back and logs the result."""
    source = Mdl.load(source_path)
    m = apply(donor, source, which, scope, log)
    for ok, text in check(donor, source, m):
        log(("ok    " if ok else "FAIL  ") + text)
    return m


def credit_line(donor) -> str:
    st = getattr(donor, "stance", None)
    if not st or not st["sequences"]:
        return ""
    import os
    src = os.path.basename(st["source"]) or "another model"
    return "%d sequences (%s) are borrowed from %s; its author's terms apply to them too." % (
        len(st["sequences"]), ", ".join(x[1] for x in st["sequences"][:6]) + (" ..." if len(st["sequences"]) > 6 else ""), src)


def check(target: Mdl, source: Mdl, borrowed: Mdl, log=None) -> list:
    """Reads the borrowed model's sequences back and compares them to what was meant. Returns [(ok, text)]."""
    out = []
    st = getattr(borrowed, "stance", None)
    if not st:
        return out
    names = {b.name: i for i, b in enumerate(source.bones)}
    link = {i: names[b.name] for i, b in enumerate(target.bones) if b.name in names}
    copy = {i for i in link if st["scope"] == "body" or arm_bone(target.bones[i].name)}
    worst = 0.0
    src_by_label = {}
    for i, s in enumerate(source.sequences):
        src_by_label.setdefault(s["label"], i)
    for ti, label, _old, nf in st["sequences"]:
        a_b = borrowed.raw_animation(ti)
        a_s = _resample(source.raw_animation(src_by_label[label]), nf, bool(source.sequences[src_by_label[label]]["flags"] & LOOPING))
        for i in copy:
            d = np.abs(a_b[:, :, i] - a_s[:, :, link[i]])
            worst = max(worst, float(d[..., :3].max()), float(d[..., 3:].max()) * 57.29578 / 10.0)
    ok = worst < 0.05
    out.append((ok, "borrowed stance: %d sequences read back, worst difference from the source %.4f (units; degrees/10 for angles)" % (len(st["sequences"]), worst)))
    done = {t for t, *_ in st["sequences"]}
    redone = set(st.get("reencoded", []))
    changed = 0
    for i in range(len(target.sequences)):
        if i in done or i in redone:
            continue
        s0, s1 = target.sequences[i], borrowed.sequences[i]
        if s0["seqgroup"] == 0 and (s0["animindex"] != s1["animindex"] or s0["numframes"] != s1["numframes"]):
            changed += 1
    out.append((changed == 0, "every sequence not borrowed keeps its own animation data" if changed == 0 else "%d other sequences changed" % changed))
    if redone:
        scale = np.array([b.scale for b in borrowed.bones])
        tol = float(scale.max()) * 0.6
        diff = max(float(np.abs(target.raw_animation(i) - borrowed.raw_animation(i)).max()) for i in sorted(redone))
        out.append((diff <= tol, "%d sequences were re-encoded with a wider range for the borrowed poses; their motion is the same (worst difference %.5f)"
                    % (len(redone), diff)))
    return out
