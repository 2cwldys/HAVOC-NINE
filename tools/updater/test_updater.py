#!/usr/bin/env python3
# test_updater.py -- end-to-end test of H9XASH-Updater in a scratch folder: a local git origin with a
# small H9XASH tree, an install over a player's existing folder, an update after a change in the
# origin, a check-only run, refusal while a program runs from the folder, an update that fails part
# way and undoes itself, recovery from an unfinished update, rollback, the ZIP source over a local
# web server, the LFS pointer guard, the web source (publish_files.py's output served by a
# stand-in for the site's files/ with the same hiding rule: install, 304, a delta, pruning, a
# resumed and a damaged download, rollback, a missing file, a bad manifest), and the account step
# against a stand-in for havoc9.org.
#
#   py -3 test_updater.py --work D:\temp\updater-work\test                 (runs the .py)
#   py -3 test_updater.py --work D:\temp\updater-work\test --exe ..\..\dist\H9XASH-Updater.exe
#
# --work is required: the test never picks a temporary folder by itself. It deletes and remakes
# <work>\updater-test each run. Needs git on PATH. No network: everything is on 127.0.0.1.

import argparse
import hashlib
import http.server
import json
import os
import shutil
import subprocess
import sys
import random
import re
import threading
import time
import urllib.error
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import h9link  # noqa: E402

FAILS = []
TMP = {}


def check(cond, what):
    print(('  ok    ' if cond else '  FAIL  ') + what)
    if not cond:
        FAILS.append(what)


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data if isinstance(data, bytes) else data.encode('ascii'))


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def sha(path):
    return hashlib.sha256(read(path)).hexdigest()


def git(cwd, *args):
    subprocess.run(['git', '-c', 'core.autocrlf=false', '-c', 'user.name=t', '-c', 'user.email=t@t'] + list(args),
                   cwd=cwd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def updater(args, cmd, expect=0, what=None):
    p = subprocess.run(cmd + ['--yes', '--skip-link', '--no-pause'] + args, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, env=dict(os.environ, PYTHONIOENCODING='utf-8', **TMP))
    out = p.stdout.decode('utf-8', 'replace')
    check(p.returncode == expect, '%s exits %d (got %d)' % (what or ' '.join(args[:1]), expect, p.returncode))
    if p.returncode != expect:
        print(out)
    return out


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a):
        pass


class Gated(http.server.BaseHTTPRequestHandler):
    """A stand-in for the site's files/, with the rule the nginx, Caddy and Apache configs carry:
    404 without the updater's header and User-Agent, 404 for any name but a SHA-256 or
    manifest.json (so no listing), ETag and If-None-Match, and Range."""
    root = None
    seen = []

    def log_message(self, *a):
        pass

    def do_GET(self):
        name = self.path.split('?')[0]
        ok = self.headers.get('X-H9-Updater') == '1' and (self.headers.get('User-Agent') or '').startswith('H9XASH-Updater/')
        m = re.match(r'^/files/([0-9a-f]{64}|manifest\.json)$', name)
        path = os.path.join(Gated.root, m.group(1)) if m else None
        if not ok or not m or not os.path.isfile(path):
            return self.answer(404, b'', name)
        data = read(path)
        etag = '"%s"' % hashlib.sha256(data).hexdigest()[:16]
        if self.headers.get('If-None-Match') == etag:
            return self.answer(304, b'', name, etag)
        rng = re.match(r'^bytes=(\d+)-$', self.headers.get('Range') or '')
        if rng:
            start = int(rng.group(1))
            if start >= len(data):
                return self.answer(416, b'', name)
            return self.answer(206, data[start:], name, etag, 'bytes %d-%d/%d' % (start, len(data) - 1, len(data)))
        self.answer(200, data, name, etag)

    def answer(self, code, body, name, etag=None, content_range=None):
        Gated.seen.append((name.rsplit('/', 1)[-1], code, self.headers.get('Range')))
        self.send_response(code)
        if etag:
            self.send_header('ETag', etag)
        if content_range:
            self.send_header('Content-Range', content_range)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def fetch(url, headers):
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=10) as r:
            return r.status
    except urllib.error.HTTPError as e:
        return e.code


class Server(http.server.ThreadingHTTPServer):
    # the updater opens several connections at once; with the usual queue of 5, Windows resets the rest now and then
    request_queue_size = 128


def serve(directory, handler=Quiet):
    srv = Server(('127.0.0.1', 0), lambda *a, **k: handler(*a, directory=directory, **k))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv, 'http://127.0.0.1:%d' % srv.server_address[1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', required=True)
    ap.add_argument('--exe')
    ap.add_argument('--mb', type=int, default=1048576, help='bytes in the "megabyte" of the large files: 16384 where a virus'
                    ' scanner stalls larger downloads from 127.0.0.1 (a web shield does)')
    a = ap.parse_args()
    MB = a.mb
    base = os.path.join(os.path.abspath(a.work), 'updater-test')
    if os.path.isdir(base):
        shutil.rmtree(base, onerror=lambda fn, p, _e: (os.chmod(p, 0o666), fn(p)))
    os.makedirs(base)
    # The one-file exe unpacks itself into TMP while it runs: keep that in the scratch folder too.
    TMP['TMP'] = TMP['TEMP'] = os.path.join(base, 'tmp')
    os.makedirs(TMP['TMP'])
    cmd =[os.path.abspath(a.exe)] if a.exe else [sys.executable, '-E', '-s', os.path.join(HERE, 'h9xash_updater.py')]
    origin, h = os.path.join(base, 'origin'), os.path.join(base, 'origin', 'H9XASH')
    install, cache = os.path.join(base, 'games', 'H9XASH'), os.path.join(base, 'games', 'cache')
    common = ['--dir', install, '--cache', cache, '--source', 'git',
              '--repo', 'file:///' + origin.replace('\\', '/')]

    print('origin v1')
    os.makedirs(h)
    git(origin, 'init', '-q')
    git(origin, 'symbolic-ref', 'HEAD', 'refs/heads/main')
    git(origin, 'config', 'uploadpack.allowFilter', 'true')
    git(origin, 'config', 'uploadpack.allowAnySHA1InWant', 'true')
    write(os.path.join(origin, 'VERSION.txt'), 'Build:     test-1\n')
    with open(os.path.join(HERE, '..', '..', 'stage-h9xash.ps1'), 'rb') as f:
        stage = f.read().decode('latin-1')
    write(os.path.join(origin, 'stage-h9xash.ps1'), stage + "\n$SkipNames += @('testonly_player.cfg')\n")
    write(os.path.join(origin, 'xash3d-h9-patches', 'overlay', 'networking.ini'), '[client]\nlist_bot=stock\n')
    write(os.path.join(origin, 'xash3d-h9-patches', 'overlay', 'terms_seen.ini'), '; the stock file\n\nterms_seen = 0\n')
    write(os.path.join(origin, 'README.txt'), 'not in H9XASH, never fetched into the install\n')
    files = {
        'HAVOC 9.exe': b'MZ fake exe\0\1\2', 'h9xash.bat': '@echo off\necho hi\n', 'ts/liblist.gam': 'game "TS"\n',
        'ts/sound/x.wav': b'RIFF\0\0\0\0WAVE\n\n\x00\x01', 'ts/remove_me.txt': 'old\n', 'ts/keep_me.txt': 'old\n',
        'ts/zz_late.txt': 'v1\n', 'ts/folder with space/a b.txt': 'x\n',
        'ts/addons/amxmodx/data/gamedata/common.games/entities.games/gearbox/offsets-csittingcleansuitscientist.txt': 'deep\n',
        # the developer's own files, which never reach a player
        'ts/config.cfg': 'name "dev"\n', 'user_id.ini': '[client]\nid=' + 'a' * 32 + '\n', 'networking.ini': 'dev\n',
        'terms_seen.ini': 'terms_seen = 1\n', 'ts_mods/17/42/maps/devmap.bsp': b'dev',
        'ts/tempdecal.wad': b'WAD3dev', 'ts/opengl.cfg.bak': 'x\n', 'ts/testonly_player.cfg': 'x\n',
        'ts/logs/L1.log': 'x\n', 'device_id.ini': '[device]\nid=' + 'b' * 32 + '\n',
        # the developer's database, which never reaches a player, and a map's SQL file, which does
        'ts/addons/amxmodx/data/sqlite3/arp.sq3': b'SQLite format 3\0dev', 'ts/stray.db': b'dev',
        'ts/addons/amxmodx/configs/arp/maps/h9_test/h9_test.sql': "INSERT OR IGNORE INTO arp_jobs VALUES ('Citizen',10,'');\n",
    }
    for rel, data in files.items():
        write(os.path.join(h, rel), data)
    git(origin, 'add', '-A')
    git(origin, 'commit', '-q', '-m', 'v1')

    print('a player\'s existing folder')
    player = {'ts/config.cfg': 'name "me"\n', 'user_id.ini': '[client]\nid=' + 'c' * 32 + '\n',
              'ts/tempdecal.wad': b'WAD3mine', 'ts/logos/myspray.png': b'png', 'ts/save/s.sav': b's',
              'ts/console_history.txt': 'rcon_password x\n', 'ts/screenshots/a.bmp': b'b',
              'ts/liblist.gam': 'game "TS" (old)\n', 'ts/testonly_player.cfg': 'mine\n',
              'ts_mods/mods.lst': 'on 17\n', 'ts_mods/17/42/maps/mine.bsp': b'mine', 'ts_mods/local/my pack/sound/a.wav': b'mine',
              'ts/addons/amxmodx/data/sqlite3/arp.sq3': b'SQLite format 3\0mine'}
    for rel, data in player.items():
        write(os.path.join(install, rel), data)
    before = {rel: sha(os.path.join(install, rel)) for rel in player if rel != 'ts/liblist.gam'}

    def players_untouched(when):
        check(all(sha(os.path.join(install, r)) == s for r, s in before.items()), 'player files untouched ' + when)

    print('refusals')
    updater(['--dir', os.path.join(HERE, 'x'), '--source', 'git'], cmd, 1, 'a folder inside a git checkout')

    print('install over the existing folder')
    out = updater(common, cmd, 0, 'install')
    rel_ok = [r for r in files if not any(x in r for x in ('config.cfg', 'user_id', 'networking', 'tempdecal',
                                                           '.bak', 'testonly', 'logs/', 'device_id', 'sqlite3', '.db',
                                                           'terms_seen', 'ts_mods'))]
    check(all(read(os.path.join(install, r)).replace(b'\r\n', b'\n') == (files[r] if isinstance(files[r], bytes)
              else files[r].encode()) for r in rel_ok), 'every game file installed with its content')
    check(read(os.path.join(install, 'h9xash.bat')) == b'@echo off\r\necho hi\r\n', '.bat files get CRLF line ends')
    check(read(os.path.join(install, 'ts/sound/x.wav')) == files['ts/sound/x.wav'], 'binary files byte for byte')
    check(read(os.path.join(install, 'networking.ini')).startswith(b'[client]\r\nlist_bot=stock'),
          'networking.ini seeded from the overlay template')
    check(read(os.path.join(install, 'terms_seen.ini')) == b'; the stock file\r\n\r\nterms_seen = 0\r\n',
          'terms_seen.ini seeded from the overlay template, not the developer\'s own')
    check(not os.path.exists(os.path.join(install, 'ts_mods/17/42/maps/devmap.bsp')), 'the developer\'s mods not installed')
    write(os.path.join(install, 'terms_seen.ini'), 'terms_seen = 1\r\n')
    before['terms_seen.ini'] = sha(os.path.join(install, 'terms_seen.ini'))
    check(not os.path.exists(os.path.join(install, 'ts/opengl.cfg.bak')) and not os.path.exists(
        os.path.join(install, 'device_id.ini')) and not os.path.exists(os.path.join(install, 'ts/logs/L1.log')),
        'the developer\'s backups, device id and logs not installed')
    check(not os.path.exists(os.path.join(install, 'README.txt')), 'nothing outside H9XASH\\ installed')
    check(os.path.isdir(os.path.join(install, 'ts/addons/amxmodx/data/vault')), 'empty vault folder made')
    check(not os.path.exists(os.path.join(install, 'ts/stray.db')), 'the developer\'s database not installed')
    check(read(os.path.join(install, 'ts/addons/amxmodx/data/sqlite3/arp.sq3')) == b'SQLite format 3\0mine',
          'the player\'s own database is not replaced')
    check(os.path.isfile(os.path.join(install, 'ts/addons/amxmodx/configs/arp/maps/h9_test/h9_test.sql')),
          'a map\'s SQL file is installed')
    players_untouched('after install')
    st = json.load(open(os.path.join(install, '.h9xash-updater', 'installed.json')))
    check(len(st['files']) == len(rel_ok), 'installed.json owns the %d game files' % len(rel_ok))
    check('build test-1' in out, 'release build shown')

    print('no change: up to date')
    out = updater(common, cmd, 0, 'second run')
    check('up to date' in out, 'reports up to date')

    print('origin v2')
    write(os.path.join(h, 'ts/liblist.gam'), 'game "TS" v2\n')
    write(os.path.join(h, 'ts/new dir/new.txt'), 'new\n')
    write(os.path.join(h, 'ts/zz_late.txt'), 'v2\n')
    write(os.path.join(h, 'ts/video.cfg'), 'dev video\n')
    write(os.path.join(origin, 'xash3d-h9-patches', 'overlay', 'terms_seen.ini'), '; a newer stock file\n\nterms_seen = 0\n')
    write(os.path.join(origin, 'VERSION.txt'), 'Build:     test-2\n')
    os.remove(os.path.join(h, 'ts/remove_me.txt'))
    os.remove(os.path.join(h, 'ts/keep_me.txt'))
    git(origin, 'add', '-A')
    git(origin, 'commit', '-q', '-m', 'v2')
    write(os.path.join(install, 'ts/keep_me.txt'), 'edited by the player\n')
    v1_liblist = read(os.path.join(install, 'ts/liblist.gam'))

    out = updater(common + ['--check'], cmd, 0, 'check only')
    check('changed files      2' in out and 'new files          1' in out and 'removed files      1' in out,
          'check shows 1 new, 2 changed, 1 removed')
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'check changed nothing')

    print('refuses while a program runs from the folder')
    fake = os.path.join(install, 'fakegame.exe')
    shutil.copyfile(os.path.join(os.environ.get('SystemRoot', 'C:\\Windows'), 'System32', 'PING.EXE'), fake)
    proc = subprocess.Popen([fake, '-n', '30', '127.0.0.1'], stdout=subprocess.DEVNULL)
    try:
        out = updater(common, cmd, 1, 'update while fakegame.exe runs')
        check('is running from this folder' in out, 'says the program is running')
    finally:
        proc.kill()
        proc.wait()
    os.remove(fake)
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'nothing changed while it ran')

    print('an update that fails part way undoes itself')
    held = open(os.path.join(install, 'ts/zz_late.txt'), 'rb')
    try:
        out = updater(common, cmd, 1, 'update with ts\\zz_late.txt held open')
    finally:
        held.close()
    check('Putting every file back' in out, 'says it puts the files back')
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'the file it had replaced is back')
    check(not os.path.exists(os.path.join(install, 'ts/new dir/new.txt')), 'the file it had added is gone')

    print('update')
    out = updater(common, cmd, 0, 'update')
    check(read(os.path.join(install, 'ts/liblist.gam')).replace(b'\r\n', b'\n') == b'game "TS" v2\n', 'changed file updated')
    check(os.path.isfile(os.path.join(install, 'ts/new dir/new.txt')), 'new file added')
    check(not os.path.exists(os.path.join(install, 'ts/remove_me.txt')), 'file the release removed is removed')
    check(read(os.path.join(install, 'ts/keep_me.txt')) == b'edited by the player\n', 'removed-but-edited file kept')
    check(not os.path.exists(os.path.join(install, 'ts/video.cfg')), 'a player-file name in the release not installed')
    players_untouched('after update')

    print('recovery from an unfinished update')
    journal = os.path.join(install, '.h9xash-updater', 'rollback', 'journal.jsonl')
    lines = read(journal).decode().splitlines()
    write(journal, '\n'.join(l for l in lines if '"done"' not in l) + '\n')
    out = updater(common + ['--check'], cmd, 0, 'run after an update that did not finish')
    check('did not finish' in out, 'notices the unfinished update')
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'and undid it')
    out = updater(common, cmd, 0, 'update again')

    print('rollback')
    out = updater(['--dir', install, '--cache', cache, '--rollback'], cmd, 0, 'rollback')
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'changed file back to v1')
    check(not os.path.exists(os.path.join(install, 'ts/new dir/new.txt')), 'added file removed')
    check(read(os.path.join(install, 'ts/remove_me.txt')).replace(b'\r\n', b'\n') == b'old\n', 'removed file back')
    players_untouched('after rollback')
    updater(['--dir', install, '--cache', cache, '--rollback'], cmd, 1, 'second rollback (nothing left)')
    out = updater(common + ['--check'], cmd, 0, 'check after rollback')
    check('changed files      2' in out, 'the next update would install v2 again')

    print('LFS pointer guard')
    write(os.path.join(h, 'ts/maps/m.bsp'), 'version https://git-lfs.github.com/spec/v1\noid sha256:' + '0' * 64 + '\nsize 9\n')
    git(origin, 'add', '-A')
    git(origin, 'commit', '-q', '-m', 'v3 pointer')
    out = updater(common, cmd, 1, 'release with an LFS pointer')
    check('Git LFS pointers' in out, 'refuses to install pointer files')
    check(read(os.path.join(install, 'ts/liblist.gam')) == v1_liblist, 'and changed nothing')

    print('ZIP source')
    web = os.path.join(base, 'web')
    zinstall = os.path.join(base, 'games2', 'H9XASH')
    zcommon = ['--dir', zinstall, '--cache', os.path.join(base, 'games2', 'cache'), '--source', 'zip']

    def make_zip(extra, later=0):
        os.makedirs(web, exist_ok=True)
        path = os.path.join(web, 'H9XASH.zip')
        with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as zf:
            for rel, data in dict(files, **extra).items():
                if rel in ('ts/config.cfg', 'user_id.ini', 'device_id.ini'):
                    continue
                zf.writestr('H9XASH/' + rel, data)
        t = time.time() + later
        os.utime(path, (t, t))
    make_zip({'networking.ini': '[client]\nzip stock\n', 'terms_seen.ini': 'terms_seen = 0\n', 'ts/tempdecal.wad': b'WAD3stock'})
    srv, url = serve(web)
    try:
        zc = zcommon + ['--zip-url', url + '/H9XASH.zip']
        updater(zc, cmd, 0, 'install from the ZIP')
        check(read(os.path.join(zinstall, 'ts/tempdecal.wad')) == b'WAD3stock', 'stock spray seeded from the ZIP')
        check(read(os.path.join(zinstall, 'networking.ini')) == b'[client]\nzip stock\n', 'networking.ini from the ZIP')
        check(read(os.path.join(zinstall, 'terms_seen.ini')) == b'terms_seen = 0\n', 'terms_seen.ini from the ZIP')
        write(os.path.join(zinstall, 'terms_seen.ini'), 'terms_seen = 1\r\n')
        out = updater(zc, cmd, 0, 'ZIP unchanged')
        check('unchanged since the last download' in out and 'up to date' in out, 'no download when unchanged')
        make_zip({'networking.ini': 'zip v2\n', 'terms_seen.ini': 'terms_seen = 0\n; v2\n', 'ts/tempdecal.wad': b'WAD3v2', 'ts/zip_new.txt': 'n\n'}, later=5)
        out = updater(zc, cmd, 0, 'ZIP changed')
        check(os.path.isfile(os.path.join(zinstall, 'ts/zip_new.txt')), 'new file from the new ZIP')
        check(read(os.path.join(zinstall, 'networking.ini')) == b'[client]\nzip stock\n', 'seeded files never replaced')
        check(read(os.path.join(zinstall, 'terms_seen.ini')) == b'terms_seen = 1\r\n', 'a Yes to the terms survives the update')
    finally:
        srv.shutdown()

    print('a patch with a letter (ts/h9_patch.txt): the manifest\'s "patch"')
    lstage = os.path.join(base, 'letter', 'stage')
    write(os.path.join(lstage, 'HAVOC 9.exe'), b'MZ')
    write(os.path.join(lstage, 'ts/liblist.gam'), 'game "TS"\r\n')
    for text, want in ((None, None), ('1.75a after acafc704e3af\r\n', 'a'), ('1.75b', 'b'), ('1.74c\r\n', None), ('1.75ab', None), ('1.755', None)):
        if text is not None:
            write(os.path.join(lstage, 'ts/h9_patch.txt'), text)
        lfiles = os.path.join(base, 'letter', 'files')
        subprocess.run([sys.executable, '-I', os.path.join(HERE, 'publish_files.py'), lstage, lfiles, '--build', '1.75'],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        lman = json.load(open(os.path.join(lfiles, 'manifest.json')))
        check(lman['build'] == '1.75' and lman.get('patch') == want, 'letter of %r is %r' % (text, want))

    print('web source: stage-h9xash.ps1\'s publish step and the site\'s files/')
    wstage = os.path.join(base, 'web', 'stage', 'H9XASH')
    wfiles = os.path.join(base, 'web', 'files')
    rnd = random.Random(9)
    big1 = bytes(rnd.getrandbits(8) for _ in range(3 * MB))
    game = {'CHANGELOG.txt': b'the release\'s own\r\n', 'ts/user.scr': b'the release\'s\r\n', 'rcbot/team0.rld': b'\0\1', 'HAVOC 9.exe': b'MZ web\0', 'h9xash.bat': b'@echo off\r\n', 'h9xash.sh': b'#!/bin/sh\n',
            'ts/liblist.gam': b'game "TS" web1\r\n', 'ts/maps/big.bsp': big1, 'ts/a.txt': b'same\r\n',
            'ts/b.txt': b'same\r\n', 'ts/gone.txt': b'v1 only\r\n', 'ts/empty.cfg': b''}
    stock = {'networking.ini': b'[client]\r\nweb stock\r\n', 'terms_seen.ini': b'terms_seen = 0\r\n', 'ts/config.cfg': b'name "Player"\r\n',
             'ts/tempdecal.wad': b'WAD3webstock'}
    seeds = ['--seed', 'networking.ini', '--seed', 'terms_seen.ini', '--seed', 'ts\\config.cfg', '--seed', 'ts\\tempdecal.wad']

    def publish(build, expect=0):
        p = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'publish_files.py'), wstage, wfiles,
                            '--build', build] + seeds, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        check(p.returncode == expect, 'publish %s exits %d (got %d)' % (build, expect, p.returncode))
        if p.returncode != expect:
            print(p.stdout.decode('utf-8', 'replace'))
        return p.stdout.decode('utf-8', 'replace')

    def blobs():
        return set(n for n in os.listdir(wfiles) if re.match(r'^[0-9a-f]{64}$', n))

    for rel, data in dict(game, **stock).items():
        write(os.path.join(wstage, rel), data)
    write(os.path.join(wstage, 'user_id.ini'), '[client]\r\nid=%s\r\n' % ('a' * 32))
    publish('web-0', 1)
    check(not os.path.exists(os.path.join(wfiles, 'manifest.json')), 'a player\'s file in the stage stops the publish')
    os.remove(os.path.join(wstage, 'user_id.ini'))
    publish('web-1')
    man = json.load(open(os.path.join(wfiles, 'manifest.json')))
    check(len(man['files']) == len(game) and len(man['seeds']) == 4, 'manifest: every game file, and 4 seeds')
    check(blobs() == set(hashlib.sha256(d).hexdigest() for d in list(game.values()) + list(stock.values())),
          'each distinct file stored once, named by its SHA-256')
    check([e['mode'] for e in man['files'] if e['path'] == 'h9xash.sh'] == ['0755'], '.sh files have mode 0755')
    check(os.path.isfile(os.path.join(wfiles, '.htaccess')), '.htaccess for Apache hosts written')
    Gated.root = wfiles
    srv = Server(('127.0.0.1', 0), Gated)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    wurl = 'http://127.0.0.1:%d/files/' % srv.server_address[1]
    good = {'X-H9-Updater': '1', 'User-Agent': 'H9XASH-Updater/test'}
    try:
        check(fetch(wurl + 'manifest.json', {'User-Agent': 'Mozilla/5.0'}) == 404 and
              fetch(wurl + 'manifest.json', {'User-Agent': 'H9XASH-Updater/test'}) == 404 and
              fetch(wurl + 'manifest.json', good) == 200 and fetch(wurl, good) == 404 and
              fetch(wurl + '.htaccess', good) == 404, 'the stand-in hides files/ as the server rules do')
        winst = os.path.join(base, 'games5', 'H9XASH')
        write(os.path.join(winst, 'ts/config.cfg'), 'name "me"\r\n')
        wcommon = ['--dir', winst, '--cache', os.path.join(base, 'games5', 'cache'), '--web-url', wurl]
        wcache = os.path.join(base, 'games5', 'cache', 'web', 'files')
        Gated.seen = []
        updater(wcommon, cmd, 0, 'install from the web (the default source)')
        check(all(read(os.path.join(winst, r)) == d for r, d in game.items()), 'every game file installed byte for byte')
        check(read(os.path.join(winst, 'networking.ini')) == stock['networking.ini'] and
              read(os.path.join(winst, 'terms_seen.ini')) == stock['terms_seen.ini'] and
              read(os.path.join(winst, 'ts/tempdecal.wad')) == stock['ts/tempdecal.wad'], 'missing seeds put in')
        check(read(os.path.join(winst, 'ts/config.cfg')) == b'name "me"\r\n', 'the player\'s config.cfg untouched')
        got = [n for n, c, _r in Gated.seen if c == 200 and n != 'manifest.json']
        want = set(hashlib.sha256(d).hexdigest() for d in list(game.values()) + [stock['networking.ini'], stock['terms_seen.ini'],
                                                                                 stock['ts/tempdecal.wad']] if d)
        check(len(got) == len(set(got)) and set(got) == want, 'each needed file downloaded once (an empty one not '
              'at all, and not the seed of the player\'s own config.cfg)')
        check(os.path.isfile(os.path.join(winst, 'ts/empty.cfg')) and not read(os.path.join(winst, 'ts/empty.cfg')),
              'an empty file is installed without a download')
        check(not os.path.isdir(wcache) or not os.listdir(wcache), 'the download cache emptied after the update')
        Gated.seen = []
        out = updater(wcommon, cmd, 0, 'second web run')
        check('up to date' in out and Gated.seen == [('manifest.json', 304, None)],
              'second run: manifest answered 304, nothing downloaded')

        print('web v2: one changed, one new, one removed')
        write(os.path.join(wstage, 'ts/liblist.gam'), b'game "TS" web2\r\n')
        write(os.path.join(wstage, 'ts/new.txt'), b'new in 2\r\n')
        os.remove(os.path.join(wstage, 'ts/gone.txt'))
        v1_gone = hashlib.sha256(game['ts/gone.txt']).hexdigest()
        publish('web-2')
        check(v1_gone in blobs() and os.path.isfile(os.path.join(wfiles, 'manifest.previous.json')),
              'the previous release\'s files stay published')
        Gated.seen = []
        out = updater(wcommon + ['--check'], cmd, 0, 'web check only')
        check([n for n, c, _r in Gated.seen if n != 'manifest.json'] == [] and read(
            os.path.join(winst, 'ts/liblist.gam')) == game['ts/liblist.gam'], 'check only: no file downloaded, none changed')
        # the game's menu asks the same in the background (--check-json): the counts, written whole, nothing changed
        cj = os.path.join(winst, '.h9xash-updater', 'check.json')
        Gated.seen = []
        updater(wcommon + ['--check-json', cj], cmd, 0, 'web check for the game (--check-json)')
        with open(cj, 'r', encoding='ascii') as f:
            got = json.load(f)
        check(got.get('ok') == '1' and got.get('build') == 'web-2' and got.get('new') == '1' and got.get('changed') == '1' and
              got.get('removed') == '1' and got.get('bytes') == str(len(b'game "TS" web2\r\n') + len(b'new in 2\r\n')) and
              got.get('installed_build') == 'web-1', '--check-json: the patch to web-2, one new, one changed, one removed, its bytes')
        check([n for n, c, _r in Gated.seen if n != 'manifest.json'] == [] and not os.path.exists(cj + '.tmp') and read(
            os.path.join(winst, 'ts/liblist.gam')) == game['ts/liblist.gam'], '--check-json: no file downloaded, none changed')
        Gated.seen = []
        updater(wcommon, cmd, 0, 'web update to 2')
        check(sorted(n for n, c, _r in Gated.seen if n != 'manifest.json') == sorted(
            [hashlib.sha256(b'game "TS" web2\r\n').hexdigest(), hashlib.sha256(b'new in 2\r\n').hexdigest()]),
            'only the changed and the new file downloaded')
        check(read(os.path.join(winst, 'ts/liblist.gam')) == b'game "TS" web2\r\n' and
              os.path.isfile(os.path.join(winst, 'ts/new.txt')) and not os.path.exists(os.path.join(winst, 'ts/gone.txt')),
              'changed file updated, new one added, removed one removed')
        # the same build, but a file missing and one edited: the menu offers to repair it
        os.remove(os.path.join(winst, 'ts/new.txt'))
        write(os.path.join(winst, 'ts/liblist.gam'), b'game "TS" edited\r\n')
        write(os.path.join(winst, 'ts/user.scr'), b'written by the game\r\n')  # GAME_WRITES: no damage
        write(os.path.join(winst, 'rcbot/team0.rld'), b'\2\3')
        updater(wcommon + ['--check-json', cj], cmd, 0, '--check-json with a file missing and one edited')
        with open(cj, 'r', encoding='ascii') as f:
            got = json.load(f)
        check(got.get('ok') == '1' and got.get('build') == got.get('installed_build') == 'web-2' and got.get('new') == '1' and
              got.get('changed') == '1' and got.get('removed') == '0', '--check-json: the same build, one missing, one changed')
        check('dev' not in got, '--check-json: a player\'s folder is not a developer\'s')
        os.mkdir(os.path.join(winst, '.git'))
        write(os.path.join(winst, 'CHANGELOG.txt'), b'the repository\'s\r\n')  # RELEASE_WRITES: no work of the developer's
        updater(wcommon + ['--check-json', cj], cmd, 0, '--check-json in a source checkout (the game says Ahead of Update)')
        with open(cj, 'r', encoding='ascii') as f:
            got = json.load(f)
        check(got.get('ok') == '1' and got.get('dev') == '1' and got.get('changed') == '1',
              '--check-json: a folder in a git checkout is compared and marked dev')
        # Ahead of Update, YES (h9_update repair): --no-hd --force --repair puts the published files back there too
        write(os.path.join(winst, 'ts/maps/mine.bsp'), b'my own map')
        out = updater(wcommon + ['--no-hd'], cmd, 1, 'a git checkout without --force')
        check('git checkout' in out and read(os.path.join(winst, 'ts/liblist.gam')) == b'game "TS" edited\r\n',
              'a git checkout is left alone without --force')
        updater(wcommon + ['--no-hd', '--force', '--repair'], cmd, 0, 'back to the published game (--no-hd --force --repair)')
        check(read(os.path.join(winst, 'ts/new.txt')) == b'new in 2\r\n' and read(os.path.join(winst, 'ts/liblist.gam')) ==
              b'game "TS" web2\r\n', 'the published files are back')
        check(read(os.path.join(winst, 'ts/maps/mine.bsp')) == b'my own map' and
              read(os.path.join(winst, 'ts/config.cfg')) == b'name "me"\r\n', 'an added file and the settings stay')
        updater(wcommon + ['--rollback', '--force'], cmd, 0, 'and back again (--rollback)')
        check(read(os.path.join(winst, 'ts/liblist.gam')) == b'game "TS" edited\r\n' and
              not os.path.exists(os.path.join(winst, 'ts/new.txt')), '--rollback brings the changed files back')
        os.remove(os.path.join(winst, 'ts/maps/mine.bsp'))
        os.rmdir(os.path.join(winst, '.git'))
        updater(wcommon, cmd, 0, 'repair: the missing and the edited file put back')
        check(read(os.path.join(winst, 'ts/new.txt')) == b'new in 2\r\n' and read(os.path.join(winst, 'ts/liblist.gam')) ==
              b'game "TS" web2\r\n', 'repaired')
        # damaged with its size and time as they were: only --repair, which reads every file, sees it (Up to Date, YES)
        liblist = os.path.join(winst, 'ts/liblist.gam')
        st = os.stat(liblist)
        write(liblist, b'game "TS" wEb2\r\n')
        os.utime(liblist, ns=(st.st_atime_ns, st.st_mtime_ns))
        out = updater(wcommon + ['--no-hd'], cmd, 0, 'an update over a file damaged without a new time')
        check('up to date' in out and read(liblist) == b'game "TS" wEb2\r\n', 'it is taken as unchanged')
        updater(wcommon + ['--no-hd', '--repair'], cmd, 0, '--repair over the same file')
        check(read(liblist) == b'game "TS" web2\r\n', '--repair finds it and puts it back')
        out = updater(wcommon + ['--no-hd', '--repair'], cmd, 0, '--repair with nothing wrong')
        check('up to date' in out, 'nothing wrong: nothing changed')

        print('web v3: a download cut short goes on from where it stopped')
        big3 = bytes(rnd.getrandbits(8) for _ in range(3 * MB))
        write(os.path.join(wstage, 'ts/maps/big.bsp'), big3)
        publish('web-3')
        check(v1_gone not in blobs(), 'files in neither the current nor the previous release are removed')
        sha3 = hashlib.sha256(big3).hexdigest()
        write(os.path.join(wcache, sha3 + '.part'), big3[:MB])
        Gated.seen = []
        updater(wcommon, cmd, 0, 'web update to 3 over a part-downloaded file')
        check((sha3, 206, 'bytes=%d-' % MB) in Gated.seen and read(os.path.join(winst, 'ts/maps/big.bsp')) == big3,
              'resumed with a Range request, and the file is whole')

        print('web v4: a damaged part is downloaded again')
        big4 = bytes(rnd.getrandbits(8) for _ in range(3 * MB))
        write(os.path.join(wstage, 'ts/maps/big.bsp'), big4)
        publish('web-4')
        sha4 = hashlib.sha256(big4).hexdigest()
        write(os.path.join(wcache, sha4 + '.part'), b'\0' * MB)
        Gated.seen = []
        updater(wcommon, cmd, 0, 'web update to 4 over a damaged part')
        check([c for n, c, _r in Gated.seen if n == sha4] == [206, 200] and
              read(os.path.join(winst, 'ts/maps/big.bsp')) == big4, 'the mismatch is caught, the file downloaded whole')
        updater(['--dir', winst, '--cache', os.path.join(base, 'games5', 'cache'), '--rollback'], cmd, 0, 'web rollback')
        check(read(os.path.join(winst, 'ts/maps/big.bsp')) == big3, 'rollback puts build 3\'s file back')

        print('web: the game\'s update screen (--prepare): downloaded while the game runs, put in after it')
        prep = os.urandom(3 * MB)
        write(os.path.join(wstage, 'ts/prep.bin'), prep)
        publish('web-4b')
        says = os.path.join(winst, '.h9xash-updater', 'prepare.json')
        before = {r: read(os.path.join(winst, r)) for r in ('ts/liblist.gam', 'ts/maps/big.bsp')}
        running = subprocess.Popen([shutil.copy(os.path.join(os.environ['SystemRoot'], 'System32', 'PING.EXE'), os.path.join(winst, 'ts', 'game.exe')),
                                    '-n', '60', '127.0.0.1'], stdout=subprocess.DEVNULL, creationflags=0x08000000) if os.name == 'nt' else None
        try:
            updater(wcommon + ['--prepare', says], cmd, 0, '--prepare while a program runs from the folder')
        finally:
            if running:
                running.kill()
                running.wait()
        os.remove(os.path.join(winst, 'ts', 'game.exe')) if running else None
        said = json.loads(read(says))
        check(said['step'] == 'ready' and all(isinstance(v, str) for v in said.values()), 'it says ready %r' % said)
        told = [said[k] for k in sorted(said) if k.startswith('log')]
        check(2 <= len(told) <= 6 and any(re.match(r'ts/prep\.bin   \d', t) for t in told) and re.match(r'Everything is here: \d+ files?, \d', told[-1]),
              'and names the file it downloaded, for the screen %r' % told)
        check(not os.path.exists(os.path.join(winst, 'ts/prep.bin')) and all(read(os.path.join(winst, r)) == d for r, d in before.items()),
              'no file of the game is changed')
        Gated.seen = []
        updater(wcommon + ['--silent'], cmd, 0, 'the update after it, silent')
        check(read(os.path.join(winst, 'ts/prep.bin')) == prep and [n for n, c, _r in Gated.seen if n == hashlib.sha256(prep).hexdigest()] == [],
              'it finds the file in the cache and puts it in')
        updater(wcommon + ['--prepare', says], cmd, 0, '--prepare with nothing new')
        check(json.loads(read(says))['step'] == 'none', 'it says none')
        write(os.path.join(wstage, 'ts/prep.bin'), b'two')
        publish('web-4c')
        os.remove(os.path.join(wfiles, hashlib.sha256(b'two').hexdigest()))
        updater(wcommon + ['--prepare', says], cmd, 1, '--prepare with a file missing on the site')
        said = json.loads(read(says))
        check(said['step'] == 'failed' and '(404)' in said['error'] and read(os.path.join(winst, 'ts/prep.bin')) == prep, 'it says why, and nothing is changed')
        write(os.path.join(wstage, 'ts/prep.bin'), prep)

        print('web v5: a file the manifest names is missing on the site')
        write(os.path.join(wstage, 'ts/liblist.gam'), b'game "TS" web5\r\n')
        publish('web-5')
        os.remove(os.path.join(wfiles, hashlib.sha256(b'game "TS" web5\r\n').hexdigest()))
        out = updater(wcommon, cmd, 1, 'web update with a file missing')
        check('(404)' in out and read(os.path.join(winst, 'ts/liblist.gam')) == b'game "TS" web2\r\n',
              'stops with the 404, nothing changed')

        print('web: a manifest that names a path outside the folder')
        bad = os.path.join(base, 'web', 'bad')
        write(os.path.join(bad, 'manifest.json'), json.dumps({'format': 1, 'build': 'x', 'seeds': [], 'files': [
            {'path': '../evil.txt', 'size': 1, 'sha256': '0' * 64, 'mode': '0644'}]}))
        Gated.root = bad
        out = updater(wcommon, cmd, 1, 'web manifest with ../')
        check('refuses' in out and not os.path.exists(os.path.join(base, 'games5', 'evil.txt')), 'refused, nothing written')
    finally:
        srv.shutdown()

    print('account step against a stand-in for havoc9.org')
    approved = {'n': 0}

    class Site(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            if self.path.startswith('/api/link/start'):
                body = {'status': 'ok', 'userCode': 'WDJB-MJHT', 'deviceCode': 'D' * 43, 'interval': 1,
                        'expiresIn': 30, 'linkUrl': 'http://x/link/?code=WDJB-MJHT'}
                approved['start'] = self.path
            elif self.path.startswith('/api/link/poll'):
                approved['n'] += 1
                body = {'status': 'pending'} if approved['n'] < 2 else \
                    {'status': 'approved', 'playerId': 'e' * 32, 'account': 'tester', 'token': 'T' * 43}
            else:
                body = {}
            data = json.dumps(body).encode()
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

    srv = Server(('127.0.0.1', 0), Site)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    h9link.webbrowser.open = lambda *x, **k: None
    linst = os.path.join(base, 'games3', 'H9XASH')
    # what the folder holds before: a plain id (enter_userid.cmd), its .bak, and another Windows
    # user's sealed record (made here with another key, so this user cannot open it)
    saved = h9link.ENTROPY
    h9link.ENTROPY = b'another user'
    other = h9link.protect(b'h9id=1\nid=' + b'f' * 32 + b'\n').hex()
    h9link.ENTROPY = saved
    write(os.path.join(linst, 'user_id.ini'), '[client]\r\nid=%s\r\nprotected=%s\r\n' % ('c' * 32, other))
    write(os.path.join(linst, 'user_id.ini.bak'), '[client]\r\nid=%s\r\n' % ('d' * 32))
    check(h9link.status(linst)[0] == 'not-linked', 'a plain id is not linked')
    lsite = 'http://127.0.0.1:%d' % srv.server_address[1]
    try:
        ok = h9link.link(linst, say=lambda s: None, site=lsite)
    finally:
        srv.shutdown()
    text = read(os.path.join(linst, 'user_id.ini'))
    check(ok and h9link.status(linst)[0] == 'linked', 'linked after the code is approved')
    check(b'e' * 32 not in text and b'c' * 32 not in text and b'\nid=' not in text, 'user_id.ini holds no plain id')
    check(not os.path.exists(os.path.join(linst, 'user_id.ini.bak')), 'the plain id\'s .bak is gone')
    check(text.count(b'protected=') == 2 and other.encode() in text, 'the other user\'s record is kept')
    check(text.startswith(b'; user_id.ini -- this install\'s client id.') and b'\r\n[client]\r\n' in text,
          'user_id.ini is laid out as the engine writes it')
    mine = h9link.read_store(linst)[0]
    check(mine and mine['id'] == mine['linked'] == 'e' * 32 and mine['account'] == 'tester', 'the record is the engine\'s')
    first = bytes.fromhex(h9link._client_values(text.decode().splitlines(), 'protected')[0])
    check(h9link.unprotect(first) == ('h9id=1\nid=%s\nlinked=%s\naccount=tester\ntoken=%s\nsite=%s\n'
                                      % ('e' * 32, 'e' * 32, 'T' * 43, lsite)).encode(),
          'the record, field for field in the engine\'s order, ends with site= the site the token came from')
    check(mine['site'] == lsite and h9link.status(linst)[1] == 'linked to %s account tester' % lsite[7:],
          'the link belongs to the local test site, and the status names it')

    print('the site a link belongs to (site=, as cl_h9link.c reads it)')
    sinst = os.path.join(base, 'games6', 'H9XASH')

    def sealed(record):
        write(os.path.join(sinst, 'user_id.ini'), '[client]\r\nprotected=%s\r\n' % h9link.protect(record).hex())
        return h9link.read_store(sinst)[0]
    base_rec = b'h9id=1\nid=' + b'e' * 32 + b'\nlinked=' + b'e' * 32 + b'\naccount=tester\ntoken=' + b'T' * 43 + b'\n'
    check(sealed(base_rec)['site'] == 'https://havoc9.org' and h9link.status(sinst)[0] == 'linked',
          'a linked record from before site= belongs to https://havoc9.org')
    check(sealed(base_rec + b'site=https://evil.example\n')['site'] == 'https://havoc9.org',
          'a site the game does not take counts as https://havoc9.org, as the engine reads it')
    check(sealed(base_rec + b'site=http://localhost:8090\n')['site'] == 'http://localhost:8090',
          'http://localhost:<port> is a local test site')
    check(sealed(b'h9id=1\nid=' + b'e' * 32 + b'\nsite=https://havoc9.org\n').get('linked') is None and
          h9link.status(sinst)[0] == 'not-linked', 'site= alone links nothing')
    nosite = os.path.join(base, 'games7', 'H9XASH')
    check(not h9link.link(nosite, say=lambda s: None, site='https://example.com') and not os.path.exists(nosite),
          'a site the game would not take is refused before anything is asked or written')
    dev = read(os.path.join(linst, 'device_id.ini')).decode()
    check(dev.startswith('[device]\nid=') and len(dev.strip().split('=')[1]) == 32, 'device_id.ini made in the engine form')
    check('device=' in approved.get('start', '') and 'os=' in approved.get('start', ''), 'start sends the device hash and os')
    blob = bytes.fromhex(h9link._client_values(text.decode().splitlines(), 'protected')[0])
    check(h9link.unprotect(blob) is not None, 'this Windows user opens the blob')
    down = os.path.join(base, 'games4', 'H9XASH')
    check(not h9link.link(down, say=lambda s: None, site='http://127.0.0.1:9') and not os.path.exists(
        os.path.join(down, 'device_id.ini')), 'site down: not linked, and no device_id.ini left behind')
    saved = h9link.ENTROPY
    h9link.ENTROPY = b'some other install'
    check(h9link.unprotect(blob) is None, 'the blob does not open with another key')
    h9link.ENTROPY = saved

    hd_link_from_game()
    game_checks_hidden(base)
    relaunch_through_launcher()

    print()
    print('FAILED: %d' % len(FAILS) if FAILS else 'ALL PASSED')
    return 1 if FAILS else 0


def relaunch_through_launcher():
    """--launch starts the game as a player does, through h9xash.bat (h9xash.sh), never the game's file bare."""
    import tempfile
    import h9xash_updater as u
    root = tempfile.mkdtemp(dir=os.environ.get('TEMP'))
    try:
        write(os.path.join(root, u.GAME_EXE), b'MZ')
        cmd, flags = u.launch_command(root)
        check(cmd == [os.path.join(root, u.GAME_EXE), '-game', 'ts'], 'no launcher: the game file is started with -game ts')
        write(os.path.join(root, u.GAME_LAUNCHER), b'@echo off\r\n')
        cmd, flags = u.launch_command(root)
        check(cmd is not None and cmd[-1] == os.path.join(root, u.GAME_LAUNCHER) and u.GAME_EXE not in ' '.join(cmd),
              '--launch starts the game through %s, as a player does' % u.GAME_LAUNCHER)
        check(os.name != 'nt' or flags & 0x10, 'the launcher gets its own console window on Windows')
        write(os.path.join(root, u.GAME_LAUNCHERS[0]), b'@echo off\r\n')
        cmd, flags = u.launch_command(root)
        check(cmd is not None and cmd[-1] == os.path.join(root, u.GAME_LAUNCHERS[0]),
              'the raise-limits launcher (%s) is preferred when it is there' % u.GAME_LAUNCHERS[0])
        empty = tempfile.mkdtemp(dir=os.environ.get('TEMP'))
        check(u.launch_command(empty) == (None, 0), 'neither there: nothing is started')
        shutil.rmtree(empty, ignore_errors=True)
    finally:
        shutil.rmtree(root, ignore_errors=True)


def game_checks_hidden(root):
    """The checks the game starts by itself hide a window of their own, updater.ini shows them, and nothing else hides."""
    import h9xash_updater as u
    folder = os.path.join(root, 'window')
    hidden = []
    saved = (u.hide_own_console, u.run)
    u.hide_own_console = lambda: hidden.append(1)
    u.run = lambda args: 0

    def hides(ini, *argv):
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        if ini is not None:
            write(os.path.join(folder, 'updater.ini'), ini)
        del hidden[:]
        u.main(['--dir', folder, '--no-pause'] + list(argv))
        return bool(hidden)

    out = os.path.join(folder, 'check.json')
    try:
        check(hides(None, '--check-json', out) and hides(None, '--mods', 'check'), 'the game\'s checks are hidden')
        check(hides('[window]\ngame_checks = 0\n', '--check-json', out) and hides('[hd]\noffer = 0\n', '--check-json', out)
              and hides('no ini at all', '--mods', 'check') and hides('[window]\ngame_checks = maybe\n', '--mods', 'check'),
              'updater.ini with 0, without the setting or unreadable: hidden')
        check(not hides('[window]\ngame_checks = 1\n', '--check-json', out)
              and not hides('# mine\n[hd]\noffer = 0\n\n[window]\ngame_checks = 1\n', '--mods', 'check'),
              'updater.ini with game_checks = 1: shown')
        check(not hides(None, '--yes', '--launch', '--wait-pid', '0') and not hides(None, '--status'), 'an update, a repair and a run by hand keep their window')
        example = os.path.join(HERE, '..', '..', 'H9XASH', 'updater.ini.example')
        if os.path.isfile(example):
            check(hides(read(example), '--check-json', out), 'updater.ini.example as it comes: hidden')
        said, out_was = [], sys.stdout
        u.run = lambda args: said.append((args.yes, args.no_pause, sys.stdout.name)) or 0
        try:
            quiet = hides('[window]\ngame_checks = 1\n', '--silent', '--launch', '--wait-pid', '0')
        finally:
            sys.stdout = out_was
        check(quiet and said == [(True, True, os.devnull)], '--silent: an update too is hidden, asks nothing and prints nothing')
    finally:
        u.hide_own_console, u.run = saved


def hd_link_from_game():
    """HD from the game's menu (--yes --launch) on an install with no linked account: the link is offered, and
    not linked the textures are skipped without an error; without --launch it stops as before."""
    import h9xash_updater as u
    calls = []
    saved = (h9link.supported, h9link.status, h9link.link)
    h9link.supported = lambda: True
    h9link.status = lambda install: ('not-linked', 'not linked')
    h9link.link = lambda install, **kw: calls.append(install) or False
    try:
        game = argparse.Namespace(launch=True, link_site=None)
        ok = u.hd_account_ok(game, 'X:/H9XASH', False)
        check(ok is False and calls == ['X:/H9XASH'], 'HD from the game menu, not linked: the link is offered, then HD is skipped with no error')
        raised = False
        try:
            u.hd_account_ok(argparse.Namespace(launch=False, link_site=None), 'X:/H9XASH', False)
        except u.UpdaterError:
            raised = True
        check(raised and len(calls) == 1, 'HD with --yes and nobody to ask, not linked: it stops, as before')
    finally:
        h9link.supported, h9link.status, h9link.link = saved


if __name__ == '__main__':
    sys.exit(main())
