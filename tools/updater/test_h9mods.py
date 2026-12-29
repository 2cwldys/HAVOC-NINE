#!/usr/bin/env python3
# test_h9mods.py -- h9mods.py (the updater's --mods, for the game's Browse Content) without the game, the site or an exe: a game folder
# with a ts_mods in a scratch folder, a site's stamp and author keys made on the spot, and an "author's host" on 127.0.0.1 that the
# name mods.author.net is made to lead to. No network, no other program, nothing outside --work.
#
#   py -3 test_h9mods.py --work D:\temp\h9mods-test
#
# It deletes and remakes <work>\h9mods-test each run. Needs the submodule tools/deltapatcher.

import argparse
import base64
import hashlib
import http.server
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9mods  # noqa: E402

FAILS = []
HOST = 'mods.author.net'


def check(ok, what, more=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else '   ' + str(more)))
    if not ok:
        FAILS.append(what)


client, manifest, signing, source = h9mods.deltapatcher()


# ---- keys: Ed25519 signing over DeltaPatcher's own curve arithmetic, for a test only (it takes no care to hide the key) ----------------------

class Key(object):
    def __init__(self, seed):
        h = hashlib.sha512(seed.encode()).digest()
        self.a = (int.from_bytes(h[:32], 'little') & ((1 << 254) - 8)) | (1 << 254)
        self.prefix = h[32:]
        self.raw = self.point(self.a)

    @staticmethod
    def point(s):
        x, y, z, _t = signing._mul(s, signing._G)
        i = pow(z, signing._P - 2, signing._P)
        x, y = x * i % signing._P, y * i % signing._P
        return (y | (x & 1) << 255).to_bytes(32, 'little')

    def sign(self, m):
        def h(b):
            return int.from_bytes(hashlib.sha512(b).digest(), 'little') % signing._L
        r = h(self.prefix + m)
        big = self.point(r)
        return big + ((r + h(big + self.raw + m) * self.a) % signing._L).to_bytes(32, 'little')

    def line(self, text):
        return text + 'sig %s %s\n' % (h9mods.key_id(self.raw), base64.b64encode(self.sign(text.encode())).decode())

    def sig(self, data):
        return json.dumps({'format': signing.FORMAT, 'alg': 'ed25519', 'key': signing.key_text(self.raw),
                           'manifest_sha256': hashlib.sha256(data).hexdigest(),
                           'signature': base64.b64encode(self.sign(data)).decode()})


APPROVAL, AUTHOR, OTHER = Key('approval'), Key('author'), Key('other')


# ---- the author's host ------------------------------------------------------------------------------------------------------------------

BLOBS, ASKED, MODE = {}, [], {'answer': 'well'}


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        ASKED.append((self.path, self.headers.get('Range'), self.headers.get('Host')))
        data = BLOBS.get(self.path.rsplit('/', 1)[-1])
        mode = MODE['answer']
        if mode == 'redirect':
            self.send_response(302)
            self.send_header('Location', 'https://127.0.0.1/secret')
            self.end_headers()
            return
        if data is None or not self.path.startswith('/two/blobs/') or mode == 'gone':
            return self.send_error(404)
        if mode == 'other':
            data = b'\0' * len(data)
        start = int((self.headers.get('Range') or 'bytes=0-')[6:].split('-')[0])
        self.send_response(206 if start else 200)
        if start:
            self.send_header('Content-Range', 'bytes %d-%d/%d' % (start, len(data) - 1, len(data)))
        self.send_header('Content-Length', str(len(data) - start))
        self.end_headers()
        try:
            for at in range(start, len(data), 65536):
                self.wfile.write(data[at:at + 65536])
                if mode == 'slow':
                    time.sleep(0.05)
        except ConnectionError:
            pass  # the client stopped

    def log_message(self, *_a):
        pass


class Plain(object):
    """Stands in for a TLS context: this host speaks plain http on a socket the client believes to be a checked TLS one."""

    def wrap_socket(self, sock, server_hostname=None):
        assert server_hostname == HOST
        return sock


# ---- releases ---------------------------------------------------------------------------------------------------------------------------

def tga(seed, size=200000):
    out, h = b'\0\0\2' + b'\0' * 15, hashlib.sha256(seed.encode()).digest()
    while len(out) < size:
        h = hashlib.sha256(h).digest()
        out += h
    return out[:size]


def png(w=8, h=8, extra=b''):
    def chunk(kind, body):
        return len(body).to_bytes(4, 'big') + kind + body + zlib.crc32(kind + body).to_bytes(4, 'big')
    head = w.to_bytes(4, 'big') + h.to_bytes(4, 'big') + b'\x08\x02\0\0\0'
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', head) + extra + chunk(b'IDAT', zlib.compress((b'\0' + b'\x40' * (3 * w)) * h)) + chunk(b'IEND', b'')


def author_text(mod=17, serial=1, name='Two valleys', key=AUTHOR, by=APPROVAL):
    return by.line('H9MODS-AUTHOR 1\nmod %d\nserial %d\nname %s\nkey %s\n' % (mod, serial, name, signing.key_text(key.raw)))


def package(files, day=1, label='1.0', name='Two valleys', key=AUTHOR, author=None, protect=(), store='https://%s/two/' % HOST, **more):
    entries = []
    for path, data in files.items():
        sha = hashlib.sha256(data).hexdigest()
        BLOBS[sha] = data
        entries.append(manifest.Entry(path, sha, len(data)))
    raw = manifest.Manifest(name, label, '2026-12-%02dT10:00:00Z' % day, entries, protect).to_json()
    out = {'ok': True, 'store': store, 'author': author or author_text(), 'manifest': raw.decode(), 'signature': key.sig(raw),
           'title': 'Two "valleys"; quit', 'preview': base64.b64encode(png()).decode()}
    out.update(more)
    return out


class Game(object):
    def __init__(self, folder):
        self.dir = folder
        self.mods = os.path.join(folder, 'ts_mods')
        for d in ('ts/maps', 'valve', 'ts_mods/.job', 'ts_mods/local'):
            os.makedirs(os.path.join(folder, d))
        for n in ('ts/maps/ts_lobby.bsp', 'ts/maps/ships/cargoship.bsp', 'ts/mapconfigs/ts_lobby.cfg', 'valve/halflife.wad', 'ts/keep.txt'):
            self.write(n, b'the game\'s own')

    def path(self, name):
        return os.path.join(self.dir, *name.split('/'))

    def write(self, name, data):
        os.makedirs(os.path.dirname(self.path(name)), exist_ok=True)
        with open(self.path(name), 'wb') as f:
            f.write(data)

    def read(self, name):
        try:
            with open(self.path(name), 'rb') as f:
                return f.read()
        except OSError:
            return None

    def tree(self, name=''):
        out = {}
        for root, _d, names in os.walk(self.path(name) if name else self.dir):
            for n in names:
                full = os.path.join(root, n)
                rel = os.path.relpath(full, self.path(name) if name else self.dir).replace(os.sep, '/')
                if '.deltapatcher' not in rel:
                    with open(full, 'rb') as f:
                        out[rel] = f.read()
        return out

    def state(self):
        return h9mods.read_lines(self.path('ts_mods/.job/state.txt'))

    def go(self, what, pack, version=1, mod=17, in_use=(), raw=None):
        self.write('ts_mods/.job/package.json', raw if raw is not None else json.dumps(pack).encode())
        del ASKED[:]
        h9mods.run(self.dir, what, mod, version, in_use)
        return self.state()


def link(at, to):
    if os.name == 'nt':
        subprocess.run(['cmd', '/c', 'mklink', '/J', at, to], check=True, stdout=subprocess.DEVNULL,
                       creationflags=0x08000000)  # CREATE_NO_WINDOW
    else:
        os.symlink(to, at)


ONE = {'maps/valley.bsp': tga('map', 900000), 'maps/ships/barge.bsp': tga('ship'), 'maps/valley.txt': b'A valley.\n', 'models/rock.mdl': tga('rock'), 'valley.wad': tga('wad')}
TWO = dict(ONE, **{'models/rock.mdl': tga('rock2'), 'sound/wind.wav': tga('wind', 60000)})
del TWO['maps/valley.txt']


def model(bones=0):
    """A GoldSrc model with nothing in it: the header, with this many bones said to be behind it."""
    data = bytearray(244)
    data[:8] = b'IDST' + struct.pack('<i', 10)
    struct.pack_into('<i', data, 72, len(data))
    struct.pack_into('<2i', data, 140, bones, len(data))
    return bytes(data)


def test_refused(g):
    print('what is not accepted')
    before = g.tree('ts_mods/local'), g.tree('ts')

    def no(what, pack, sign, **kw):
        s = g.go('install', pack, **kw)
        check(s.get('step') == 'failed' and sign in s.get('why', '') and not ASKED and not os.path.lexists(g.path('ts_mods/17')), what, s)

    good = package(ONE)
    no('an answer that is no JSON', None, 'could not be read', raw=b'<html>')
    no('an answer with a field missing', {'ok': True, 'author': author_text()}, 'could not be read')
    no('an answer nested without end', None, 'could not be read', raw=b'{"manifest":' + b'[' * 100000)
    no('an approval that names another author', package(ONE, author=author_text(key=OTHER)), 'not signed by the author')
    no('no approval', package(ONE, author='no'), 'no approval')
    no('an approval of another mod', package(ONE, author=author_text(mod=18)), 'no approval')
    no('an approval with a line the game does not know', package(ONE, author=APPROVAL.line(author_text().rsplit('sig ', 1)[0] + 'more 1\n')),
       'no approval')
    no('an approval with a name that would be a command', package(ONE, author=author_text(name='a";quit')), 'no approval')
    no('a release signed by another key', package(ONE, key=OTHER), 'not signed by the author')
    bad = package(ONE)
    bad['manifest'] = bad['manifest'].replace('valley.bsp', 'walley.bsp')
    no('a file list changed after signing', bad, 'not signed the way')
    no('another mod of the same author', package(ONE, name='Three valleys'), 'another mod')
    for path, sign in (('dlls/ts.dll', 'not a kind'), ('ts.rc', 'not a kind'), ('maps/a.cfg', 'not a kind'), ('mapconfigs/sub/a.txt', 'not a kind'), ('mapconfigs/a.dll', 'not a kind'),
                       ('mapconfigs/ts_lobby.cfg', 'the game has'), ('maps/mapcycle.txt', 'not a kind'),
                       ('maps/ships/a.cfg', 'not a kind'), ('maps/ships/a.dll', 'not a kind'), ('maps/ships/CargoShip.bsp', 'the game has'), ('addons/amxmodx/plugins/a.amxx', 'not a kind'), ('maps/ts_lobby.bsp', 'the game has'),
                       ('HalfLife.wad', 'the game has'), ('models/' + 'a' * 60 + '.mdl', 'longer than 63'), ('models/a%s.mdl', 'not allowed'),
                       ('models/ a.mdl', 'not allowed'), ('.deltap~1/x.mdl', '')):
        no('a file %s' % path[:40], package({path: b'x'}), sign)
    raw = package(ONE)['manifest'].replace('maps/valley.bsp', '../../ts/x.bsp').encode()
    no('a path out of the folder, signed', dict(package(ONE), manifest=raw.decode(), signature=AUTHOR.sig(raw)), 'cannot be read')
    for store in ('http://%s/two/' % HOST, 'https://127.0.0.1/two/', 'https://localhost/two/', 'https://a@%s/two/' % HOST, 'https://%s:8443/two/' % HOST,
                  'https://%s/two' % HOST, 'https://%s/two/?a=' % HOST, 'https://%s/../two/' % HOST, 'https://nas.local/two/', 'file:///c:/two/', 7):
        no('the address %s' % store, package(ONE, store=store), 'address of this mod')
    for where in ('127.0.0.1', '10.0.0.1', '192.168.1.1', '169.254.169.254', '100.64.0.1', '::1', 'fe80::1', 'fc00::1', '::ffff:10.0.0.1',
                  '64:ff9b::a00:1', '2002:a00:1::1', '0.0.0.0', '224.0.0.1'):
        check(not h9mods.is_public(where), 'the address %s is not public' % where)
    check(h9mods.is_public('93.184.216.34') and h9mods.is_public('2606:2800:220:1:248:1893:25c8:1946'), 'public addresses are')
    where, h9mods.resolve = h9mods.resolve, lambda host, port: ['93.184.216.34', '192.168.1.1']
    s = g.go('install', good)
    check(s['step'] == 'failed' and 'does not lead to a public address' in s['why'] and not ASKED, 'a name that leads into the player\'s network', s)
    h9mods.resolve = where
    for mode, sign in (('redirect', 'another address'), ('gone', 'does not have the files'), ('other', 'other files than')):
        MODE['answer'] = mode
        s = g.go('install', good)
        check(s['step'] == 'failed' and sign in s['why'] and not os.path.lexists(g.path('ts_mods/17')), 'a host that answers: %s' % mode, s)
    MODE['answer'] = 'well'
    s = g.go('install', package({'models/a.mdl': b'MZ' + b'\0' * 500}))
    check(s['step'] == 'failed' and 'not what its name says' in s['why'] and not os.path.lexists(g.path('ts_mods/17')), 'a program named .mdl', s)
    s = g.go('install', package({'models/a.mdl': model(bones=1 << 20), 'maps/a.txt': b'hello\n'}))
    check(s['step'] == 'failed' and 'refused, and nothing was changed. models/a.mdl' in s['why'] and s['why'].endswith('Tell its author.')
          and not os.path.lexists(g.path('ts_mods/17')), 'a model with a number that leads out of it', s)
    from deltapatcher import clamav, filecheck
    was = clamav.command, clamav.keep_fresh, filecheck.scan
    clamav.command, clamav.keep_fresh = lambda: ['clamscan'], lambda log: None
    filecheck.scan = lambda program, files, cancel: {f: 'Test.Thing' for f in files if open(f, 'rb').read() == ONE['models/rock.mdl']}
    s = g.go('install', good)
    check(s['step'] == 'failed' and 'models/rock.mdl (ClamAV: Test.Thing)' in s['why'] and not os.path.lexists(g.path('ts_mods/17')),
          'a file ClamAV finds something in', s)
    clamav.command, clamav.keep_fresh, filecheck.scan = was
    check(before == (g.tree('ts_mods/local'), g.tree('ts')), 'the game\'s own files are as they were')
    check(g.read('ts_mods/known.txt') is None, 'nothing of it was remembered')


def test_life(g):
    print('install, update, going back')
    pack = package(ONE)
    s = g.go('check', pack, 3)
    want = {'step': 'ask', 'id': '17', 'version': '3', 'name': 'Two valleys', 'label': '1.0', 'host': HOST, 'files': str(len(ONE)), 'older': '0',
            'size': str(sum(map(len, ONE.values()))), 'fetch': str(sum(map(len, ONE.values())))}
    check(s == want and not ASKED and not os.path.lexists(g.path('ts_mods/17')), 'the check says what the question needs and fetches nothing', s)
    s = g.go('check', dict(pack, madeFor='1.75', worksTo='1.80', by='Tank'), 3)
    check(s == dict(want, game='1.75 to 1.80'), 'which HAVOC 9 it is for', s)
    check('game' not in g.go('check', dict(pack, madeFor='1.75\nstep done', by=7), 3), 'only a version is taken for one')
    check(g.go('check', dict(pack, madeFor='1.75b', worksTo='1.80a'), 3).get('game') == '1.75b to 1.80a', 'a patch has a letter')
    s = g.go('install', dict(pack, madeFor='1.75', by='Tank'), 3)
    check(g.read('ts_mods/17/3.txt').endswith(b'game 1.75\n'), 'noted with the release', g.read('ts_mods/17/3.txt'))
    check(s['step'] == 'done' and g.tree('ts_mods/17/3') == ONE, 'installed, file for file', s)
    check(all(h == HOST for _p, _r, h in ASKED) and len(ASKED) == len(ONE), 'only the files were asked for', ASKED)
    check(h9mods.read_lines(g.path('ts_mods/17/record.txt')) ==
          {'id': '17', 'version': '3', 'before': '0', 'auto': '0', 'name': 'Two valleys quit', 'maker': 'Tank', 'from': HOST}, 'record.txt', g.read('ts_mods/17/record.txt'))
    check(g.read('ts_mods/17/preview.png') == png(), 'the picture')
    check(not [n for n in os.listdir(g.path('ts_mods/.job')) if n[0].isdigit()], 'nothing is left of the building')
    check(sorted(os.listdir(g.path('ts_mods/17/3/.deltapatcher'))) == ['hashes.json', 'lock', 'state.json', 'update.log'],
          'DeltaPatcher keeps its notes, not the download', os.listdir(g.path('ts_mods/17/3/.deltapatcher')))

    g.write('ts_mods/17/record.txt', g.read('ts_mods/17/record.txt').replace(b'auto 0', b'auto 1'))
    pack2 = package(TWO, day=5, label='1.0')
    fresh = len(TWO['models/rock.mdl']) + len(TWO['sound/wind.wav'])
    s = g.go('check', pack2, 5, in_use=[3])
    check(s['fetch'] == str(fresh) and s['have'] == '1.0' and s['older'] == '0', 'an update fetches what is new', s)
    s = g.go('install', pack2, 5, in_use=[3])
    check(s['step'] == 'done' and len(ASKED) == 2 and g.tree('ts_mods/17/5') == TWO and g.tree('ts_mods/17/3') == ONE,
          'the update is beside the release in use, which is untouched', (s, ASKED))
    r = h9mods.read_lines(g.path('ts_mods/17/record.txt'))
    check((r['version'], r['before'], r['auto']) == ('5', '3', '1'), 'the record points at the new one', r)

    s = g.go('check', pack, 3)
    check(s['older'] == '1' and s['fetch'] == '0', 'the one before is offered as OLDER, with nothing to fetch', s)
    s = g.go('install', pack, 3)
    r = h9mods.read_lines(g.path('ts_mods/17/record.txt'))
    check(s['step'] == 'done' and not ASKED and (r['version'], r['before'], r['auto']) == ('3', '5', '0'),
          'going back fetches nothing, and asks from then on', (s, r))
    check(g.go('check', pack2, 5)['older'] == '0', 'the newest one stays the newest')

    with open(g.path('ts_mods/17/5/maps/valley.bsp'), 'r+b') as f:
        f.write(b'damaged')
    check(g.tree('ts_mods/17/3')['maps/valley.bsp'][:7] == b'damaged', '(the two releases share a file on this disk)')
    s = g.go('install', pack2, 5)
    check(s['step'] == 'done' and g.tree('ts_mods/17/5') == TWO and len(ASKED) == 1, 'a damaged file is fetched again', (s, ASKED))
    s = g.go('install', pack, 3)
    check(s['step'] == 'done' and g.tree('ts_mods/17/3') == ONE and not ASKED, 'and the other release mended from it', (s, ASKED))

    g.go('install', pack2, 5)
    s = g.go('install', package(dict(TWO, **{'media/a.mp3': b'ID3' + b'a' * 900}), day=9, label='2.0'), 8, in_use=[3])
    check(sorted(n for n in os.listdir(g.path('ts_mods/17')) if n.isdigit()) == ['3', '5', '8'], 'the release the game reads stays', s)
    s = g.go('install', package(dict(TWO, **{'media/a.mp3': b'ID3' + b'b' * 900}), day=10, label='2.1'), 9)
    check(sorted(n for n in os.listdir(g.path('ts_mods/17')) if n[0].isdigit()) == ['8', '8.txt', '9', '9.txt'], 'else the last two stay', s)
    s = g.go('install', package(ONE, day=11, author=author_text(serial=2)), 10)
    s = g.go('check', package(ONE, day=12), 11)
    check(s['step'] == 'failed' and 'old approval' in s['why'], 'an older approval played back', s)
    shutil.rmtree(g.path('ts_mods/17'))
    s = g.go('check', package(ONE, day=2, author=author_text(serial=2)), 4)
    check(s['older'] == '1', 'what was accepted is remembered when the mod is gone', s)


def test_cut(g):
    print('stopping, going on, links')
    pack = package(ONE, day=20)
    MODE['answer'] = 'slow'
    t = threading.Timer(0.5, lambda: g.write('ts_mods/.job/stop', b''))
    t.start()
    s = g.go('install', pack, 1)
    t.join()
    part = os.path.join(g.path('ts_mods/.job'), '17-1', '.deltapatcher', 'cache')
    check(s['step'] == 'stopped' and not os.path.lexists(g.path('ts_mods/17')) and os.listdir(part), 'a stopped download leaves only its start', s)
    os.remove(g.path('ts_mods/.job/stop'))
    MODE['answer'] = 'well'
    left = int(g.go('check', pack, 1)['fetch'])
    s = g.go('install', pack, 1)
    check(s['step'] == 'done' and left < sum(map(len, ONE.values())) and any(r for _p, r, _h in ASKED) and g.tree('ts_mods/17/1') == ONE,
          'it goes on where it was', (left, ASKED))

    s = g.go('install', package(dict(ONE, **{'maps/valley.txt': b'other'}), day=21), 1, in_use=[1])
    check(s['step'] == 'failed' and 'Restart' in s['why'] and g.tree('ts_mods/17/1') == ONE, 'a release in use is not replaced', s)

    outside = os.path.join(os.path.dirname(g.dir), 'outside')
    os.makedirs(outside)
    with open(os.path.join(outside, 'photo.tga'), 'wb') as f:
        f.write(b'mine')
    os.makedirs(g.path('ts_mods/.job/17-2'))
    link(g.path('ts_mods/.job/17-2/models'), outside)
    s = g.go('install', package(TWO, day=22), 2)
    check(s['step'] == 'failed' and os.listdir(outside) == ['photo.tga'], 'a link where the mod is built', s)
    os.makedirs(g.path('ts_mods/.job/5-5'))
    link(g.path('ts_mods/.job/5-5/models'), outside)
    link(g.path('ts_mods/18'), outside)
    s = g.go('install', package(ONE, day=20, name='Hill', author=author_text(mod=18, name='Hill')), 1, mod=18)
    check(s['step'] == 'failed' and 'link' in s['why'], 'a mod\'s folder that is a link', s)
    s = g.go('install', package(ONE, day=20, name='Hill', author=author_text(mod=19, name='Hill')), 1, mod=19)
    check(s['step'] == 'done' and not os.path.lexists(g.path('ts_mods/.job/5-5')) and os.listdir(outside) == ['photo.tga'],
          'another mod\'s unfinished start is cleared away, not what a link in it leads to', s)
    check(h9mods.good_preview(base64.b64encode(png(401, 8)).decode()) is None and h9mods.good_preview('x') is None and
          h9mods.good_preview(base64.b64encode(png()[:-20]).decode()) is None, 'pictures the menu could not show')
    s = g.go('install', package(ONE, day=20, name='Hill', author=author_text(mod=20, name='Hill'), preview=None, title=None), 1, mod=20)
    check(s['step'] == 'done' and not os.path.lexists(g.path('ts_mods/20/preview.png')) and b'name Hill\n' in g.read('ts_mods/20/record.txt'),
          'no picture and no title do no harm', s)
    with client.Lock(g.path('ts_mods/.job')):
        s = g.go('install', package(TWO, day=25), 4)
    check(s['step'] == 'failed' and 'Another copy' in s['why'], 'two at a time', s)


def test_removed(g):
    print('the taken-down list')

    def texts(gone=((17, 'the author asked'),), serial=5, kserial=1, key=OTHER, by=APPROVAL, signer=OTHER):
        k = by.line('H9MODS-LISTKEY 1\nserial %d\nissued 1766000000\nkey %s %s\n' % (kserial, h9mods.key_id(key.raw), base64.b64encode(key.raw).decode()))
        return k + '\n' + signer.line('H9MODS-REMOVED 1\nserial %d\nissued 1766000000\n%s'
                                      % (serial, ''.join('gone %d 1766000000 %s\n' % g for g in gone)))

    def go(text):
        g.write('ts_mods/.job/removed.txt', text.encode())
        if os.path.exists(g.path('ts_mods/.job/gone.txt')):
            os.remove(g.path('ts_mods/.job/gone.txt'))
        h9mods.run(g.dir, 'removed', 0, 0)
        return g.state()['step'], g.read('ts_mods/.job/gone.txt')

    g.write('ts_mods/17/record.txt', b'id 17\n')
    good = texts()
    for what, text in (('nothing', ''), ('no signatures', 'gone 17 1 x\n'),
                       ('a list signed by another key', texts(signer=AUTHOR)), ('a list signed by the approval key', texts(signer=APPROVAL)),
                       ('another number put in', good.replace('gone 17', 'gone 18')), ('a line more', good.replace('gone 17', 'gone 3 1 x\ngone 17')),
                       ('something after it', good + 'x'), ('a word unknown', texts(gone=()).replace('issued', 'granted'))):
        check(go(text) == ('failed', None), what)
    check(go(good) == ('done', b'17 the author asked\n'), 'a good one', go(good))
    check(go(texts(gone=((3, 'x'), (17, 'a";quit')), serial=6)) == ('done', b'17 aquit\n'), 'only what is here is named, in words the game can show')
    check(go(good)[0] == 'failed', 'an old one played back')
    check(go(texts(gone=(), serial=7)) == ('done', b''), 'an empty one')
    check(go(texts(serial=8, kserial=2, key=AUTHOR, signer=AUTHOR))[0] == 'done' and go(texts(serial=9))[0] == 'failed',
          'a new list key, and the old one after it')
    check(os.path.exists(g.path('ts_mods/17/record.txt')), 'nothing was deleted by it')


def test_clamav():
    from deltapatcher import clamav
    print('the submodule tools/clamav')
    try:
        said = subprocess.run(['git', '-C', HERE, 'ls-files', '-s', '--full-name', ':/tools/clamav'], capture_output=True, text=True, creationflags=0x08000000 if os.name == 'nt' else 0)
    except OSError:
        return print('  left out: no git')
    if said.returncode or not said.stdout:
        return print('  left out: this is no clone')
    check(said.stdout.split()[:2] == ['160000', clamav.COMMIT], 'it is at the version DeltaPatcher fetches, %s' % clamav.VERSION, said.stdout)


def test_program(g):
    print('through H9XASH-Updater')
    import h9xash_updater as up
    g.write('ts_mods/.job/package.json', json.dumps(package(ONE, day=30)).encode())
    g.write('ts_mods/.job/state.txt', b'')
    rc = up.main(['--dir', g.dir, '--mods', 'check', '--mod', '17', '--mod-version', '9', '--mods-in-use', '1,2', '--game-pid', str(os.getpid())])
    check(rc == 0 and g.state()['step'] == 'ask', '--mods check', (rc, g.state()))
    rc = up.main(['--dir', g.dir, '--mods', 'install', '--mod', '17', '--mod-version', '9', '--game-pid', '999999'])
    check(rc == 0 and g.state()['step'] == 'stopped', 'it stops when the game is gone', (rc, g.state()))
    check(up.main(['--dir', g.dir, '--mods', 'check']) == 1, 'without a number it does nothing')
    check(not os.path.exists(g.path('.h9xash-updater')), 'the updater\'s own folder is not made')


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--work', required=True)
    work = os.path.join(os.path.abspath(p.parse_args().work), 'h9mods-test')
    h9mods.drop_tree(work)
    os.makedirs(work)
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    h9mods.resolve = lambda host, port: ['93.184.216.34'] if (host, port) == (HOST, 443) else []
    h9mods.dial = lambda address, port, timeout: socket.create_connection(srv.server_address, timeout)
    h9mods.h9tls._contexts = lambda: [Plain()]
    for n, test in enumerate((test_refused, test_life, test_cut, test_removed, test_program)):
        test(Game(os.path.join(work, 'game%d' % n)))
    test_clamav()
    srv.shutdown()
    print('%d wrong' % len(FAILS) if FAILS else 'all well')
    if not FAILS:
        h9mods.drop_tree(work)
    return 1 if FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
