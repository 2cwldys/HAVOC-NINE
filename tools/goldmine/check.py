#!/usr/bin/env python3
"""check.py -- whether a player model is built the way the game reads it (docs/GOLDMINE.txt, section 4).

    python tools/goldmine/check.py FILE.mdl [FILE.mdl ...]      says what is wrong with each; exit code 1 when something is
    python tools/goldmine/check.py --all <checkout of ts-model-goldmine> [--jobs 4]

The game follows the numbers in a model without asking whether they stay inside the file. This follows all of them first: every table and every
index, the animations and the triangle lists to their ends. A file with one that leads out of it, or that asks for more than the game has room
for, is refused. Nothing in the file is run or repaired. update.py asks it about each new model. Python's standard library only.
"""
import argparse, math, os, struct, subprocess, sys, tempfile

HEADER, SEQUENCE, MODEL = 244, 176, 112
MAX_BYTES = 64 << 20
# what the engine has room for (xash3d-fwgs/engine/studio.h)
BONES, VERTS, SKINS, PARTS, MESHES, GROUPS, ATTACHMENTS, CONTROLLERS = 128, 16384, 256, 32, 256, 16, 64, 32
SEQUENCES, EVENTS, SIDE, WALK = 2048, 1024, 4096, 40_000_000


class Bad(Exception):
    pass


class File:
    def __init__(self, data):
        if len(data) < HEADER:
            raise Bad("it is too short to be a model")
        if len(data) > MAX_BYTES:
            raise Bad("it is larger than %d MB" % (MAX_BYTES >> 20))
        ident, version = struct.unpack_from("<4si", data)
        if ident != b"IDST" or version != 10:
            raise Bad("it is not a model of this game")
        self.length = struct.unpack_from("<i", data, 72)[0]
        if not HEADER <= self.length <= len(data):
            raise Bad("its length is %d, the file has %d bytes" % (self.length, len(data)))
        self.data, self.steps = data, 0
        (self.flags, self.bones, self.bone_at, self.controllers, self.controller_at, self.boxes, self.box_at, self.sequences, self.sequence_at, self.groups, self.group_at,
         self.textures, self.texture_at, self.pixels_at, self.refs, self.families, self.skin_at, self.parts, self.part_at, self.attachments, self.attachment_at,
         self.extra, _, _, _, self.nodes, self.node_at) = struct.unpack_from("<I26i", data, 136)

    def room(self, at, count, size, what, most):
        """That `count` things of `size` bytes from `at` lie in the file."""
        if not 0 <= count <= most:
            raise Bad("%s: %d of them, 0 to %d are allowed" % (what, count, most))
        if count and not HEADER <= at <= self.length - count * size:
            raise Bad("%s: they lie outside the file" % what)

    def table(self, at, count, form, what, most):
        self.room(at, count, struct.calcsize(form), what, most)
        return list(struct.iter_unpack(form, self.data[at:at + count * struct.calcsize(form)])) if count else []

    def step(self, n):
        self.steps += n
        if self.steps > WALK:
            raise Bad("it takes too long to read")


def among(value, count, what, none=False):
    if not (0 <= value < count or none and value == -1):
        raise Bad("%s %d does not exist, there are %d" % (what, value, count))


def finite(values, what):
    if not all(map(math.isfinite, values)):
        raise Bad("%s: not a number" % what)


def skins(f):
    """The pictures and the table that says which mesh wears which."""
    for i, (name, _, w, h, at) in enumerate(f.table(f.texture_at, f.textures, "<64s4i", "textures", SKINS)):
        if b"\0" not in name:
            raise Bad("texture %d: its name has no end" % i)
        if not (0 < w <= SIDE and 0 < h <= SIDE):
            raise Bad("texture %d: %d x %d pixels" % (i, w, h))
        f.room(at, 1, w * h + 768, "texture %d's pixels" % i, 1)
    if f.families < 0 or f.refs < 0:
        raise Bad("skins: a number below 0")
    for (n,) in f.table(f.skin_at, f.families * f.refs, "<h", "skins", 65536):
        among(n, f.textures, "texture")


def bones(f):
    for i, row in enumerate(f.table(f.bone_at, f.bones, "<32s8i12f", "bones", BONES)):
        if not -1 <= row[1] < i:
            raise Bad("bone %d hangs on bone %d, which does not come before it" % (i, row[1]))
        for n in row[3:9]:
            among(n, f.controllers, "bone controller", none=True)
        finite(row[9:], "bone %d" % i)
    for bone, _, start, end, _, index in f.table(f.controller_at, f.controllers, "<2i2f2i", "bone controllers", CONTROLLERS):
        among(bone, f.bones, "bone", none=True); among(index, 5, "controller's channel"); finite((start, end), "bone controllers")
    for row in f.table(f.box_at, f.boxes, "<2i6f", "hitboxes", BONES):
        among(row[0], f.bones, "bone"); finite(row[2:], "hitboxes")
    for row in f.table(f.attachment_at, f.attachments, "<32s2i12f", "attachments", ATTACHMENTS):
        among(row[2], f.bones, "bone"); finite(row[3:], "attachments")
    if f.nodes:
        f.room(f.node_at, f.nodes, f.nodes if f.nodes > 0 else 1, "transitions", 256)


def sequences(f):
    f.room(f.group_at, f.groups, 104, "sequence groups", GROUPS)
    seen = set()
    for i in range(len(f.table(f.sequence_at, f.sequences, "<%ds" % SEQUENCE, "animations", SEQUENCES))):
        at = f.sequence_at + i * SEQUENCE; what = "animation %d" % i
        fps, _, _, _, events, event_at, frames, pivots, pivot_at, _, motion = struct.unpack_from("<f10i", f.data, at + 32)
        blends, anim_at = struct.unpack_from("<2i", f.data, at + 120)
        group = struct.unpack_from("<i", f.data, at + 156)[0]
        finite((fps,), what)
        f.room(event_at, events, 76, what + "'s events", EVENTS)
        f.room(pivot_at, pivots, 20, what + "'s pivots", 256)
        among(motion, max(f.bones, 1), "bone")
        if not 0 <= frames <= 65536:
            raise Bad("%s has %d frames" % (what, frames))
        if not 1 <= blends <= 32:
            raise Bad("%s has %d blends" % (what, blends))
        if group:
            raise Bad("%s is in another file, which the site cannot give out" % what)
        f.room(anim_at, blends * f.bones, 12, what + "'s frames", 32 * BONES)
        for bone in range(blends * f.bones):
            base = anim_at + bone * 12
            for offset in struct.unpack_from("<6H", f.data, base):
                if offset and (base + offset, frames) not in seen:
                    seen.add((base + offset, frames)); channel(f, base + offset, frames, what)


def channel(f, at, frames, what):
    """One bone's movement: runs of `valid` values that stand for `total` frames, as R_StudioCalcBones goes through them."""
    data, end, left, steps = f.data, f.length, max(frames, 1), 0
    while left > 0:
        if at + 2 > end:
            raise Bad(what + " goes on outside the file")
        valid, total = data[at], data[at + 1]
        at += 2 + 2 * valid
        if at > end:
            raise Bad(what + " goes on outside the file")
        if not total:
            raise Bad(what + " has a run of no frames")
        left -= total; steps += 1
    f.step(steps)


def shape(f, refs):
    for p, (_, models, base, at) in enumerate(f.table(f.part_at, f.parts, "<64s3i", "body parts", PARTS)):
        if models < 1 or base < 1:
            raise Bad("body part %d is empty" % p)
        f.room(at, models, MODEL, "body part %d's shapes" % p, 256)
        for m in range(models):
            what = "shape %d of body part %d" % (m, p)
            _, radius, meshes, mesh_at, verts, vert_bone, vert_at, norms, norm_bone, norm_at, weights, _ = struct.unpack_from("<if10i", f.data, at + m * MODEL + 64)
            finite((radius,), what)
            for count, bone_at, where, kind in ((verts, vert_bone, vert_at, "points"), (norms, norm_bone, norm_at, "normals")):
                f.room(bone_at, count, 1, "%s's %s" % (what, kind), VERTS); f.room(where, count, 12, "%s's %s" % (what, kind), VERTS)
                if count:
                    among(max(f.data[bone_at:bone_at + count]), f.bones, "bone")
                    finite(struct.unpack_from("<%df" % (count * 3), f.data, where), what)
            total = 0
            for tris, tri_at, ref, own, _ in f.table(mesh_at, meshes, "<5i", what + "'s meshes", MESHES):
                if refs is not None:
                    among(ref, refs, "skin")
                if own < 0:
                    raise Bad(what + ": a number below 0")
                total += own
                triangles(f, tri_at, verts, norms, what)
            if total > norms:
                raise Bad("%s: its meshes have %d normals, it has %d" % (what, total, norms))


def triangles(f, at, verts, norms, what):
    """The strips and fans of a mesh, up to the 0 that ends them."""
    if at < HEADER or at & 1:
        raise Bad(what + ": its triangles lie outside the file")
    while True:
        if at + 2 > f.length:
            raise Bad(what + ": its triangles go on outside the file")
        n = abs(struct.unpack_from("<h", f.data, at)[0]); at += 2
        if not n:
            return
        if at + n * 8 > f.length:
            raise Bad(what + ": its triangles go on outside the file")
        row = struct.unpack_from("<%dh" % (n * 4), f.data, at); at += n * 8
        if min(row[0::4]) < 0 or max(row[0::4]) >= verts or min(row[1::4]) < 0 or max(row[1::4]) >= norms:
            raise Bad(what + ": a triangle has a corner that does not exist")
        f.step(n)


def problem(data, textures=None):
    """What is wrong with a model, or "". textures: the bytes of the <name>t.mdl beside it, or None."""
    try:
        f, t = File(data), File(textures) if textures is not None else None
        for x in (f, t):
            if x and (x.flags & 0xC0000000 or x.extra):
                raise Bad("it uses parts of the format that player models do not have")
        wears = f if f.textures else t
        if wears is None:
            raise Bad("its textures are in another file, which is missing")
        for x in (f, t):
            if x and (x is wears or x.textures):    # without textures of its own the game takes the other file's table as well
                skins(x)
        if not f.bones or not f.parts:
            raise Bad("it has no bones or no body")
        bones(f); sequences(f); shape(f, wears.refs)
    except Bad as e:
        return str(e)
    except (struct.error, IndexError, OverflowError, MemoryError):
        return "its tables do not fit together"
    return ""


def beside(path):
    """The model's texture file, or None. Links are not followed: they could lead anywhere on this PC."""
    folder, name = os.path.split(path)
    return next((os.path.join(folder, f) for f in os.listdir(folder or ".") if f.lower() == name[:-4].lower() + "t.mdl"), None)


def read(path):
    if os.path.islink(path) or not os.path.isfile(path):
        raise Bad("it is not a file")
    if os.path.getsize(path) > MAX_BYTES:
        raise Bad("it is larger than %d MB" % (MAX_BYTES >> 20))
    with open(path, "rb") as f:
        return f.read()


def check(path):
    """problem() of a file on disk and of the texture file beside it."""
    try:
        t = beside(path)
        return problem(read(path), read(t) if t else None)
    except Bad as e:
        return str(e)


def infected(files, program="clamscan"):
    """{file: what ClamAV calls it} for those of the files it finds something in. Stops the program when it could not look at all of them."""
    if not files:
        return {}
    with tempfile.TemporaryDirectory(prefix="goldmine-scan-") as tmp:
        listed = os.path.join(tmp, "files.txt")
        with open(listed, "w", encoding="utf-8", newline="\n") as f:
            f.write("".join(os.path.abspath(p) + "\n" for p in files))
        r = subprocess.run([program, "--no-summary", "--infected", "--stdout", "--max-filesize=%dM" % (MAX_BYTES >> 20), "--file-list=" + listed], capture_output=True, text=True, encoding="utf-8", errors="replace")
    # 0: nothing found, 1: something found, anything else: it did not do its work
    if r.returncode not in (0, 1):
        raise SystemExit("ClamAV could not look at the new models (%d): %s" % (r.returncode, (r.stderr or r.stdout).strip()[:500]))
    by, out = {os.path.abspath(p): p for p in files}, {}
    for line in r.stdout.splitlines():
        path, _, name = line.rpartition(": ")
        if name.endswith(" FOUND") and path in by:
            out[by[path]] = name[:-6]
    if bool(out) != (r.returncode == 1):
        raise SystemExit("ClamAV's answer was not understood: " + r.stdout.strip()[:500])
    return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="*"); ap.add_argument("--all"); ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args(); files = list(a.files)
    if a.all:
        for d, _, names in os.walk(os.path.join(a.all, "models", "player")):
            low = {n.lower() for n in names}
            files += [os.path.join(d, n) for n in names if n.lower().endswith(".mdl") and not (n.lower().endswith("t.mdl") and n.lower()[:-5] + ".mdl" in low)]
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(a.jobs) as ex:
        bad = [(f, p) for f, p in zip(files, ex.map(check, files, chunksize=8)) if p]
    for f, p in bad:
        print("%s: %s" % (f, p))
    print("%d models, %d refused" % (len(files), len(bad)))
    sys.exit(1 if bad else 0)
