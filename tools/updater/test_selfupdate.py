#!/usr/bin/env python3
# test_selfupdate.py -- the built H9XASH-Updater, run from inside the game folder as the menu's Update Game button runs it
# (updater\h9xash-update.exe, the copy every update keeps current), updates its own file: directly where Windows allows it,
# else by renaming the running copy aside (.h9old), which the next run deletes. H9XASH-Updater.exe at the top of the folder
# is never part of an update. Then --wait-pid: a program running from the folder is waited for before any file is replaced.
# Windows only (ping.exe, copied into the folder, stands in for the running game).
#
#   py -3 test_selfupdate.py --work D:\temp\updater-work --exe ..\..\dist\H9XASH-Updater.exe
#
# --work is required: the test deletes and remakes <work>\selfupdate-test each run. Needs git on PATH. No network.

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
FAILS = []


def check(ok, what):
    print(('  ok    ' if ok else '  FAIL  ') + what)
    if not ok:
        FAILS.append(what)


def write(p, data):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'wb') as f:
        f.write(data if isinstance(data, bytes) else data.encode('utf-8'))


def sha(p):
    with open(p, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def git(cwd, *a):
    subprocess.run(['git', '-c', 'core.autocrlf=false', '-c', 'user.name=t', '-c', 'user.email=t@t'] + list(a), cwd=cwd, check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', required=True)
    ap.add_argument('--exe', required=True)
    a = ap.parse_args()
    exe = os.path.abspath(a.exe)
    base = os.path.join(os.path.abspath(a.work), 'selfupdate-test')
    if os.path.isdir(base):
        shutil.rmtree(base, onerror=lambda fn, p, _e: (os.chmod(p, 0o666), fn(p)))
    tmp = os.path.join(base, 'tmp')
    os.makedirs(tmp)
    env = dict(os.environ, TMP=tmp, TEMP=tmp, PYTHONIOENCODING='utf-8')
    origin, h = os.path.join(base, 'origin'), os.path.join(base, 'origin', 'H9XASH')
    install, cache = os.path.join(base, 'games', 'H9XASH'), os.path.join(base, 'games', 'cache')
    common = ['--dir', install, '--cache', cache, '--source', 'git', '--repo', 'file:///' + origin.replace('\\', '/'),
              '--yes', '--skip-link', '--no-pause', '--no-hd']

    def run(cmd, what, expect=0):
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, cwd=base)
        out = p.stdout.decode('utf-8', 'replace')
        check(p.returncode == expect, '%s exits %d (got %d)' % (what, expect, p.returncode))
        if p.returncode != expect:
            print(out)
        return out

    def commit(build, message):
        write(os.path.join(origin, 'VERSION.txt'), 'Build:     %s\n' % build)
        git(origin, 'add', '-A')
        git(origin, 'commit', '-q', '-m', message)

    os.makedirs(h)
    git(origin, 'init', '-q')
    git(origin, 'symbolic-ref', 'HEAD', 'refs/heads/main')
    git(origin, 'config', 'uploadpack.allowFilter', 'true')
    git(origin, 'config', 'uploadpack.allowAnySHA1InWant', 'true')
    shutil.copyfile(os.path.join(HERE, '..', '..', 'stage-h9xash.ps1'), os.path.join(origin, 'stage-h9xash.ps1'))
    write(os.path.join(origin, 'xash3d-h9-patches', 'overlay', 'networking.ini'), '[client]\nlist_bot=stock\n')
    write(os.path.join(h, 'HAVOC 9.exe'), b'MZ fake game\0')
    write(os.path.join(h, 'ts', 'liblist.gam'), 'game "TS"\n')
    write(os.path.join(h, 'ts', 'v.txt'), 'v1\n')
    write(os.path.join(h, 'H9XASH-Updater.exe'), open(exe, 'rb').read())
    write(os.path.join(h, 'updater', 'h9xash-update.exe'), open(exe, 'rb').read())
    commit('self-1', 'v1')

    print('install v1 with the built updater from outside the folder')
    run([exe] + common, 'install v1')
    check(not os.path.exists(os.path.join(install, 'H9XASH-Updater.exe')), 'H9XASH-Updater.exe at the top is never installed by an update')
    managed = os.path.join(install, 'updater', 'h9xash-update.exe')
    check(os.path.isfile(managed) and sha(managed) == sha(exe), 'the folder has the managed copy, updater\\h9xash-update.exe')

    print('v2: a new managed copy in the release, and a game file')
    v2 = b'MZ the next updater\0' + os.urandom(64)
    write(os.path.join(h, 'updater', 'h9xash-update.exe'), v2)
    write(os.path.join(h, 'ts', 'v.txt'), 'v2\n')
    commit('self-2', 'v2')

    print('the managed copy updates the folder, itself among it')
    run([managed] + common, 'update from inside the folder')
    check(open(os.path.join(install, 'ts', 'v.txt')).read() == 'v2\n', 'the game file is v2')
    with open(managed, 'rb') as f:
        check(f.read() == v2, 'updater\\h9xash-update.exe is the new one')
    aside = managed + '.h9old'
    check(not os.path.isfile(aside) or sha(aside) == sha(exe), 'the one that ran was replaced (directly, or renamed aside as .h9old)')
    print('  (replaced %s)' % ('by renaming the running copy aside' if os.path.isfile(aside) else 'directly: this Windows lets a running program be replaced'))
    write(aside, b'left over')

    print('the next run deletes what was put aside')
    run([exe] + common, 'the next run')
    check(not os.path.exists(aside), 'h9xash-update.exe.h9old is gone')

    print('--wait-pid: a program running from the folder is waited for, then the update goes ahead')
    game = os.path.join(install, 'HAVOC 9.exe')
    shutil.copyfile(os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'ping.exe'), game)
    g = subprocess.Popen([game, '-n', '7', '127.0.0.1'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    write(os.path.join(h, 'ts', 'v.txt'), 'v3\n')
    commit('self-3', 'v3')
    t0 = time.time()
    out = run([exe] + common + ['--wait-pid', str(g.pid)], 'update with --wait-pid while the game runs')
    took = time.time() - t0
    check(g.poll() is not None, 'the game had ended before the updater went on')
    check(took >= 4, 'the updater waited for it (%.1f s)' % took)
    with open(os.path.join(install, 'ts', 'v.txt')) as f:
        check(f.read() == 'v3\n', 'the game file is v3')
    check('Waiting for the game to close' in out, 'it said it was waiting')

    print()
    print('ALL PASSED' if not FAILS else '%d FAILED' % len(FAILS))
    return 1 if FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
