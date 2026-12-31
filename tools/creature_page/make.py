"""A page that shows a creature from every side: the live model, every movement, every sound.
python make.py <spec.json> <parts folder> <moves.json> <sounds folder> <out folder>
parts: <part>.json + <part>.jpg or .png, and <part>_m.jpg/.png where a strain's colour goes (red veins, green wounds, blue lamps)"""
import base64, glob, html, io, json, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def text(path):
    """a picture (as jpg) or a sound as text"""
    if path.endswith('.png'):
        from PIL import Image
        b = io.BytesIO(); Image.open(path).convert('RGB').save(b, 'JPEG', quality=87); return base64.b64encode(b.getvalue()).decode()
    with open(path, 'rb') as f: return base64.b64encode(f.read()).decode()


def find(folder, name): return next((p for p in (f'{folder}/{name}.jpg', f'{folder}/{name}.png') if os.path.exists(p)), None)


def main(spec, parts, moves, sounds, out):
    os.makedirs(out, exist_ok=True)
    with open(spec, encoding='utf-8') as f: S = json.load(f)
    P, bad = {}, []
    for n in sorted({p for k in S['kinds'].values() for p in k['parts']}):
        pic = find(parts, n)
        if not pic or not os.path.exists(f'{parts}/{n}.json'): bad.append(f'part {n}'); continue
        with open(f'{parts}/{n}.json') as f: P[n] = json.load(f)
        P[n]['img'] = text(pic); m = find(parts, n + '_m')
        if m: P[n]['marks'] = text(m)
    W = {os.path.basename(f)[:-4]: text(f) for f in sorted(glob.glob(sounds + '/*.wav'))}
    def names(x): return [x] if isinstance(x, str) else [q for y in x for q in names(y)] if isinstance(x, list) else []
    used = {n for g in S['lines'] + S['noises'] for n, _ in g[1:]} | {n for c in S['cues'] for s, *_ in c[1:] for n in names(s)}
    bad += [f'sound {n}' for n in sorted(used - set(W))]
    if bad: sys.exit('missing: ' + ', '.join(bad))
    for n, d in (('parts', P), ('sounds', {n: W[n] for n in sorted(used | {v for k in S['kinds'].values() for v in k.get('sounds', {}).values() if v})}), ('spec', S)):
        with open(f'{out}/{n}.json', 'w') as f: json.dump(d, f, separators=(',', ':'))
    shutil.copy(moves, out + '/moves.json')
    with open(HERE + '/page.html', encoding='utf-8') as f: g = f.read()
    with open(out + '/index.html', 'w', encoding='utf-8', newline='\n') as f: f.write(g.replace('{{title}}', html.escape(S['title'])).replace('{{search}}', html.escape(S['search'])))
    print(out, {f: os.path.getsize(f'{out}/{f}') // 1024 for f in sorted(os.listdir(out))}, 'KB')


if __name__ == '__main__':
    if len(sys.argv) != 6: sys.exit(__doc__)
    main(*sys.argv[1:])
