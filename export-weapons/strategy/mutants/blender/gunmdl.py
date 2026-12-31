"""The heavy mutants for the game's model file: python gunmdl.py <parts folder> <out folder>     -> <name>.json for msscript/models/monsters/heavy_mutant.mjs, and <picture>.rgb"""
import json, math, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gunmoves
from gunrig import NAMES, PIV, PAR
FPS = 20; BRIGHT = 1.28
UP = {**PAR, 'gun': 'spine3', 'belt0': 'spine2', **{f'belt{i}': f'belt{i - 1}' for i in range(1, 8)}, 'tube0': 'head', **{f'tube{i}': f'tube{i - 1}' for i in range(1, 5)}}
ORDER = ['pelvis']      # parents before children
while len(ORDER) < len(NAMES): ORDER += [b for b in NAMES if b not in ORDER and UP[b] in ORDER]
GUN = [n for n in gunmoves.M if n[1] != '_']
def of(*pre): return [n for n in gunmoves.M if n[:2] in pre]
# name: scale, movements, body parts (group -> its choices), pictures that come in a strain's colours
FILES = {
    'heavy_mutant': (1.25, GUN, {'head': ['head4', 'head1', 'head3', 'head2'], 'arms': ['arms1', 'arms3', 'arms2'], 'trunk': ['trunk4', 'trunk1', 'trunk3'], 'pads': ['pads4', 'pads6', 'pads1', 'pads3'], 'weapon': ['gun', 'launcher'], 'legs': ['legs']}, ('head', 'arms', 'trunk1')),
    'heavy_mutant_warlord': (1.35, GUN, {'head': ['head2', 'head4', 'head1', 'head3'], 'arms': ['arms3', 'arms1', 'arms2'], 'trunk': ['trunk2'], 'pads': ['pads2'], 'weapon': ['launcher', 'gun'], 'legs': ['legs']}, ('head', 'arms')),
    'heavy_mutant_crusher': (1.28, of('h_'), {'head': ['head1', 'head2', 'head3', 'head4'], 'arms': ['arms2', 'arms3', 'arms1'], 'trunk': ['trunk5'], 'pads': ['pads5', 'pads1'], 'weapon': ['hammer'], 'legs': ['legs']}, ('head', 'arms', 'trunk5')),
    'heavy_mutant_ripper': (1.15, of('m_', 'f_'), {'head': ['head2', 'head1', 'head3', 'head4'], 'arms': ['arms2', 'arms1', 'arms3'], 'trunk': ['trunk5'], 'weapon': ['machetes', None], 'legs': ['legs']}, ('head', 'arms', 'trunk5')),
    'heavy_mutant_hive': (.94, GUN, {'head': ['head4', 'head1', 'head3', 'head2'], 'arms': ['arms1', 'arms2', 'arms3'], 'trunk': ['trunk4'], 'pads': ['pads4', 'pads6'], 'weapon': ['gun'], 'legs': ['legs']}, ('head', 'arms')),
}
STRAINS = ('toxic', 'acid', 'alpha')


def euler(R):
    """turns about x, y, z as the engine puts them together (z, then y, then x)"""
    y = math.asin(max(-1, min(1, -R[2, 0]))); return [math.atan2(R[2, 1], R[2, 2]), y, math.atan2(R[1, 0], R[0, 0])]


def main(src, out):
    os.makedirs(out, exist_ok=True); D = {}
    def part(n):
        if n not in D:
            with open(f'{src}/{n}.json') as f: d = json.load(f)
            t = list({tuple(sorted(c[0] for c in t)): t for t in reversed(d['t'])}.values()); v = np.array(d['v']); b = np.array([NAMES.index(x) for x in d['b']]); D[n] = (v, b, t, d['size'])
            for k in ('', *('_' + s for s in STRAINS)):
                if os.path.exists(f'{src}/{n}{k}.png'): x = np.array(Image.open(f'{src}/{n}{k}.png').convert('RGB')).astype(float) * BRIGHT; np.clip(x, 0, 255).astype('u1').tofile(f'{out}/{n}{k}.rgb')
        return D[n]
    P0 = np.array([PIV[b] for b in NAMES]); I = {b: i for i, b in enumerate(NAMES)}; J = [I[b] for b in ORDER]; U = [-1 if UP[b] is None else ORDER.index(UP[b]) for b in ORDER]
    for name, (scale, moves, groups, dyed) in FILES.items():
        L = [part(n) for g in groups.values() for n in g if n and n not in ('gun', 'launcher', 'hammer', 'machetes')]; V_ = np.concatenate([l[0] for l in L]); B_ = np.concatenate([l[1] for l in L]); seqs = []; tall = 0
        for n in moves:
            m = gunmoves.M[n]; N = max(2, round(m['sec'] * FPS)); F = []; spin = 0.
            for i in range(N + 1):
                p = m['f'](m['sec'] * i / N if not m['loop'] or i < N else 0.)
                if n == 'fire': spin = 25. * i          # 300 degrees a round of it: six barrels, so it closes
                if n == 'spinup': spin = 25. * N * (i / N) ** 2.4 / 2.4
                if spin: a = math.radians(spin); c, s = math.cos(a), math.sin(a); p.R['rotor'] = p.turn('gun') @ np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
                R = np.array([p.turn(b) for b in NAMES]); T = np.array([p.place(b) for b in NAMES]); X = np.einsum('nij,nj->ni', R[B_], V_ - P0[B_]) + T[B_]; z = X[:, 2].min(); T[:, 2] -= z if 'die' in n or 'roll' in n or z < 0 else 0; f = []
                for b, u in zip(J, U):
                    if u < 0: r, t = R[b], T[b]
                    else: q = J[u]; r = R[q].T @ R[b]; t = R[q].T @ (T[b] - T[q])
                    f.append([*(t * scale).round(4).tolist(), *[round(v, 5) for v in euler(r)]])
                F.append(f)
                if n in ('idle', 'h_idle', 'm_idle') and i == 0: tall = float(X[:, 2].max() - z) * scale
            A = np.array(F); A[:, :, 3:] = np.unwrap(A[:, :, 3:], axis=0); seqs.append(dict(name=n, fps=FPS, loops=m['loop'], movement=[round(m['move'] * scale, 2) if m['loop'] else 0, 0, 0], events=[dict(frame=min(N, round(e[0] * FPS)), event=e[1], type=0, options=e[2]) for e in m['ev'] if e[2] != 'drop' and e[2] != 'gear'], frames=A.round(5).tolist()))
        parts, pics = [], []
        for g, choice in groups.items():
            M = []
            for n in choice:
                if n is None: M.append(dict(name='none', meshes=[])); continue
                v, b, t, size = part(n); q = v - P0[b]; S = np.zeros((len(v), 3))
                for tri in t: a_, b_, c_ = (v[c[0]] for c in tri); w = np.cross(b_ - a_, c_ - a_); [S.__setitem__(c[0], S[c[0]] + w) for c in tri]
                S = S / np.maximum(1e-9, np.linalg.norm(S, axis=1, keepdims=True)); pics += [n] if n not in pics else []
                M.append(dict(name=n, pic=n, v=(q * scale).round(3).tolist(), b=[ORDER.index(NAMES[i]) for i in b], n=S.round(4).tolist(), t=[[[c[0], round(c[1] * size), round((1 - c[2]) * size)] for c in tri] for tri in t]))
            parts.append(dict(name=g, models=M))
        def tip(n, bone): v, b, _, _ = part(n); k = b == I[bone]; x = v[k]; e = x[x[:, 0] > x[:, 0].max() - 3]; return [ORDER.index(bone), ((V(x[:, 0].max() + 1, *e[:, 1:].mean(0)) - PIV[bone]) * scale).round(2).tolist()]
        V = lambda *a: np.array(a, float); w = [n for n in groups['weapon'] if n]; at = [tip('gun', 'gun') if 0 else (tip('gun', 'rotor') if 'gun' in w else [ORDER.index('handR'), [0, 0, 0]]), tip('launcher', 'gun') if 'launcher' in w else [ORDER.index('handL'), [0, 0, 0]], [ORDER.index('head'), [6 * scale, 0, 2 * scale]], [ORDER.index('spine3'), [0, 0, 4 * scale]]]
        with open(f'{out}/{name}.json', 'w') as f: json.dump(dict(name=name, scale=scale, tall=round(tall, 1), bones=[dict(name=b, parent=u) for b, u in zip(ORDER, U)], sequences=seqs, parts=parts, pics=[dict(name=n, size=part(n)[3], strains=[s for s in STRAINS if any(n.startswith(d) for d in dyed) and os.path.exists(f'{out}/{n}_{s}.rgb')]) for n in pics], attachments=at), f, separators=(',', ':'))
        print(name, len(seqs), 'movements', sum(len(s['frames']) for s in seqs), 'frames,', round(tall), 'units tall,', len(pics), 'pictures', os.path.getsize(f'{out}/{name}.json') // 1024, 'KB', flush=True)


if __name__ == '__main__': main(*sys.argv[1:3])
