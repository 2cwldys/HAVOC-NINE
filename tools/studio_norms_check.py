#!/usr/bin/env python3
"""studio_norms_check.py -- finds studio models whose meshes claim more normals than their submodel has, the models a glow shell crashed.

    python tools/studio_norms_check.py [FOLDER_OR_MDL ...]     (default: H9XASH/ts/models)
    python tools/studio_norms_check.py --self-test

The renderer lights a submodel mesh by mesh, walking each mesh's numnorms through the submodel's norminfo (one bone per normal) and
normals. A model whose meshes add up to more normals than the submodel holds sent that walk past the end of both arrays: the bytes it
found there were taken as bone numbers (up to 235 on the damaged RepuHeavy and RepuTengu variants, whose added lens mesh, chrome_lens.bmp,
counts the 16 normals of the lens under it again). With a chrome face, and every face is chrome under a glow shell, R_StudioSetupChrome
wrote chromeup[] and chromeage[] of those "bones" over normaltable[], and the glow shell's g_studio.chrome[normaltable[v]] then read far
outside ref_gl.dll: the access violation in R_StudioBuildArrayChromeMesh after using Spice (arp_h9_spice_glow).
engine-h9-glowshellguard.patch stops the walk at the submodel's own normals. This tool names the models that need it, and for each one
replays the stock walk the way gl_studio.c lays out studio_draw_state_t, to say whether the glow shell read an index outside the tables.

Exit 0 always when scanning (the list is the answer); the self-test exits 1 on a failure. Standard library only.
"""
import os
import struct
import sys

MAXSTUDIOVERTS = 16384
MAXSTUDIOBONES = 128
HDR_NUMBONES = 4 + 4 + 64 + 4 + 12 * 5 + 4      # studiohdr_t.numbones
HDR_NUMBODYPARTS = HDR_NUMBONES + 64            # numbodyparts, bodypartindex follows


def _i32(d, o):
    return struct.unpack_from('<i', d, o)[0]


def _tricmds(d, at):
    """(vertex, normal) of every vertex of a mesh's triangle commands"""
    out = []
    while True:
        n = struct.unpack_from('<h', d, at)[0]
        at += 2
        if n == 0:
            return out
        for _ in range(abs(n)):
            v, ni = struct.unpack_from('<hh', d, at)
            out.append((v, ni))
            at += 8


def check_model(d):
    """the submodels whose meshes claim more normals than they have, each with the stock glow shell's bad reads"""
    if d[:4] != b'IDST':
        return []
    nbp, bpi = _i32(d, HDR_NUMBODYPARTS), _i32(d, HDR_NUMBODYPARTS + 4)
    found = []
    for p in range(nbp):
        bp = bpi + p * 76
        nm, mi = _i32(d, bp + 64), _i32(d, bp + 72)
        for m in range(nm):
            mo = mi + m * 112
            nmesh, meshi, nv, nn, nib = _i32(d, mo + 72), _i32(d, mo + 76), _i32(d, mo + 80), _i32(d, mo + 92), _i32(d, mo + 96)
            meshes = [(_i32(d, meshi + k * 20 + 4), _i32(d, meshi + k * 20 + 12)) for k in range(nmesh)]
            claimed = sum(c for _, c in meshes)
            if claimed <= nn:
                continue
            # normaltable[] as R_StudioBuildNormalTable leaves it
            table = {v: -1 for v in range(nv)}
            tris = [_tricmds(d, tri) for tri, _ in meshes]
            for t in tris:
                for v, ni in t:
                    if table.get(v, -1) < 0:
                        table[v] = ni
            # the stock walk: chromeage[b] lies over normaltable[b - 128], chromeup[b] over normaltable[(12 b - 2048) / 4 ...]
            k, bones = 0, []
            for _, c in meshes:
                for _ in range(c):
                    b = d[nib + k] if nib + k < len(d) else 0
                    bones.append(b)
                    k += 1
            for b in bones:
                if b >= MAXSTUDIOBONES:
                    table[b - MAXSTUDIOBONES] = 1 << 20            # a frame count
                off = 12 * b - 2048
                for c in range(3):
                    if off + 4 * c >= 0:
                        table[(off + 4 * c) // 4] = 0x3F000000     # a float's bits
            bad = sum(1 for t in tris for v, _ in t if not (-1 <= table.get(v, -1) < MAXSTUDIOVERTS))
            found.append({'bodypart': p, 'model': m, 'normals': nn, 'claimed': claimed, 'highest_bone': max(bones[nn:] or [0]),
                          'shell_reads_outside': bad})
    return found


def scan(paths):
    n = hit = 0
    for root in paths:
        files = [root] if os.path.isfile(root) else [os.path.join(dp, f) for dp, _, fs in os.walk(root) for f in fs if f.lower().endswith('.mdl')]
        for f in sorted(files):
            n += 1
            try:
                with open(f, 'rb') as fh:
                    found = check_model(fh.read())
            except (OSError, struct.error) as e:
                print('%s: unreadable (%s)' % (f, e))
                continue
            for x in found:
                hit += 1
                print('%s: bodypart %d model %d: %d normals, its meshes claim %d (bone bytes past the end up to %d); stock glow shell reads outside '
                      'the tables: %d' % (f, x['bodypart'], x['model'], x['normals'], x['claimed'], x['highest_bone'], x['shell_reads_outside']))
    print('%d models, %d submodels claim more normals than they have' % (n, hit))
    return 0


def _model(mesh_norms, numnorms, tail):
    """a model of one bodypart, one submodel, a triangle per mesh, every vertex 0..2 and normal 0..2; norminfo followed by `tail`"""
    hdr = bytearray(HDR_NUMBODYPARTS + 8)
    hdr[:4] = b'IDST'
    body = bytearray()
    base = len(hdr)
    bp_at = base
    sm_at = bp_at + 76
    mesh_at = sm_at + 112
    tri_at = mesh_at + 20 * len(mesh_norms)
    tri = struct.pack('<h', 3) + b''.join(struct.pack('<hhhh', v, v, 0, 0) for v in range(3)) + struct.pack('<h', 0)
    nib = tri_at + len(tri) * len(mesh_norms)
    struct.pack_into('<ii', hdr, HDR_NUMBODYPARTS, 1, bp_at)
    bp = bytearray(76)
    struct.pack_into('<i', bp, 64, 1)
    struct.pack_into('<i', bp, 72, sm_at)
    sm = bytearray(112)
    struct.pack_into('<iiii', sm, 72, len(mesh_norms), mesh_at, 3, 0)
    struct.pack_into('<ii', sm, 92, numnorms, nib)
    meshes = b''.join(struct.pack('<iiiii', 1, tri_at + i * len(tri), 0, n, 0) for i, n in enumerate(mesh_norms))
    body = bp + sm + meshes + tri * len(mesh_norms) + bytes(numnorms) + bytes(tail)
    return bytes(hdr) + bytes(body)


def self_test():
    fails = []
    def ok(cond, label):
        print(('ok    ' if cond else 'FAIL  ') + label)
        if not cond:
            fails.append(label)
    ok(check_model(_model([3], 3, [200] * 8)) == [], 'meshes that claim the submodel\'s normals: nothing found')
    r = check_model(_model([3, 3], 3, [235, 200, 128]))
    ok(len(r) == 1 and r[0]['claimed'] == 6 and r[0]['normals'] == 3, 'a mesh that counts the normals again: found, 6 claimed of 3')
    ok(len(r) == 1 and r[0]['highest_bone'] == 235, 'the bytes past norminfo read as bones: 235')
    ok(len(r) == 1 and r[0]['shell_reads_outside'] > 0, 'the stock glow shell reads outside the tables on it')
    r = check_model(_model([3, 3], 3, [5, 6, 7]))
    ok(len(r) == 1 and r[0]['shell_reads_outside'] == 0, 'past the end but small bytes: found, and no read outside')
    ok(check_model(b'IDSQ' + bytes(300)) == [], 'not a studio model: nothing')
    print('%d failed' % len(fails))
    return 1 if fails else 0


if __name__ == '__main__':
    args = sys.argv[1:]
    if args == ['--self-test']:
        sys.exit(self_test())
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    sys.exit(scan(args or [os.path.join(here, 'H9XASH', 'ts', 'models')]))
