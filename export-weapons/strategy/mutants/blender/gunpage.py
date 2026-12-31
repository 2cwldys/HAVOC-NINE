"""The minigun mutants for a browser: python gunpage.py <parts folder> <out folder>    -> <part>.json/.jpg and moves.json"""
import json, sys, os, glob
from PIL import Image
from gunrig import NAMES, PIV
import gunmoves as g, numpy as np
src, out = sys.argv[1:3]; FPS = 20
def quat(R):
    t = np.trace(R)
    if t > 0: s = 2 * (t + 1) ** .5; q = [(R[2, 1] - R[1, 2]) / s, (R[0, 2] - R[2, 0]) / s, (R[1, 0] - R[0, 1]) / s, s / 4]
    else: i = int(np.argmax(np.diag(R))); j, k = (i + 1) % 3, (i + 2) % 3; s = 2 * max(1e-9, 1 + R[i, i] - R[j, j] - R[k, k]) ** .5; q = [0, 0, 0, (R[k, j] - R[j, k]) / s]; q[i] = s / 4; q[j] = (R[j, i] + R[i, j]) / s; q[k] = (R[k, i] + R[i, k]) / s
    return q
for f in glob.glob(src + '/*.json') if len(sys.argv) < 4 else []:
    n = os.path.basename(f)[:-5]; d = json.load(open(f)); json.dump(dict(v=[round(x * 40) for p in d['v'] for x in p], b=[NAMES.index(b) for b in d['b']], t=[c[0] for t in d['t'] for c in t], u=[round(x * 4000) for t in d['t'] for c in t for x in c[1:]]), open(f'{out}/{n}.json', 'w'), separators=(',', ':')); Image.open(f'{src}/{n}.png').convert('RGB').save(f'{out}/{n}.jpg', quality=86); os.path.exists(f'{src}/{n}_m.png') and Image.open(f'{src}/{n}_m.png').convert('RGB').save(f'{out}/{n}_m.jpg', quality=88)
SET = {'gun': ('head4', 'arms1', 'trunk4', 'pads4', 'legs'), 'hammer': ('head1', 'arms2', 'trunk5', 'pads5', 'legs'), 'blades': ('head2', 'arms2', 'trunk5', 'legs')}; P0 = np.array([PIV[b] for b in NAMES]); body = {}
for w, L in SET.items(): D = [json.load(open(f'{src}/{n}.json')) for n in L]; body[w] = (np.concatenate([np.array(d['v']) for d in D]), np.concatenate([[NAMES.index(b) for b in d['b']] for d in D]))
MV = []
for n, m in g.M.items():
    N = max(2, round(m['sec'] * FPS)); F = []; V_, B_ = body[m['w']]
    for i in range(N if m['loop'] else N + 1):
        p = m['f'](m['sec'] * i / N); R = np.array([p.turn(b) for b in NAMES]); T = np.array([p.place(b) for b in NAMES]); z = (np.einsum('nij,nj->ni', R[B_], V_ - P0[B_]) + T[B_])[:, 2].min(); T[:, 2] -= z if ('die' in n or 'roll' in n or z < 0) else 0; F.append([int(round(x)) for r, t in zip(R, T) for x in [*(np.array(quat(r)) * 1000), *(t * 20)]])
    MV.append(dict(n=n, w=m['w'], sec=round(m['sec'], 3), loop=m['loop'], move=round(m['move'], 1), ev=[[round(e[0], 3), e[2]] for e in m['ev']], f=F))
json.dump(dict(names=NAMES, piv=[[round(float(x), 3) for x in PIV[b]] for b in NAMES], moves=MV), open(out + '/moves.json', 'w'), separators=(',', ':')); print(len(MV), 'movements', os.path.getsize(out + '/moves.json') // 1024, 'KB')
