#!/usr/bin/env python3
# test_server_custom.py -- what a server's owner changed stays through an update (docs\SERVER_CUSTOM.txt): the published files
# are made from a small repository with a history, served from this PC, and installed into folders under --work.
#
#   py -3 test_server_custom.py --work D:\temp\updater-work [--exe ..\..\dist\H9XASH-Updater.exe]
import argparse
import json
import os
import shutil
import subprocess
import sys
import threading

import test_updater as t
from test_updater import HERE, TMP, Gated, Server, check, git, read, updater, write

C = 'ts/addons/amxmodx/configs/'
META = 'ts/addons/metamod/plugins.ini'


def crlf(*lines):
    return ('\r\n'.join(lines) + '\r\n').encode()


def release(n):
    """The settings files of release n: 0 is an old ZIP, 1 to 3 are published."""
    plugins = ['; AMX Mod X plugins', 'admin.amxx', 'adminvote.amxx\t\t; vote commands', ';stats.amxx', 'ts_matchmode.amxx']
    plugins += ['old_mode.amxx'] if n < 2 else ['; the new mode', 'new_mode.amxx']
    plugins += [] if n < 1 else ['since_one.amxx']
    plugins += [';late.amxx' if n < 2 else 'late.amxx']  # shipped off, then on
    plugins += [] if n < 3 else ['third.amxx']
    return {
        'HAVOC 9.exe': b'MZ', 'h9xash.bat': b'@echo off\r\n', 'ts/liblist.gam': crlf('game "TS" %d' % n),
        C + 'plugins.ini': crlf(*plugins),
        C + 'modules.ini': crlf(';mysql', ';sqlite', 'tsx', *(['hamsandwich'] if n > 1 else [])),
        META: crlf('; Metamod', 'win32   addons\\amxmodx\\dlls\\amxmodx_mm.dll', 'win32   addons\\EntMod\\dlls\\EntMod_MM.dll',
                   *(['win32  addons\\msscript\\msscript_mm.dll'] if n > 1 else [])),
        C + 'ts_matchmode.cfg': crlf('tsm_rounds %d' % n), C + 'ts_rtv.cfg': crlf('rtv %d' % n), C + 'users.ini': crlf('; admins %d' % n),
        'ts/server.cfg': crlf('mp_timelimit 0', 'h9_new %d' % n), C + 'plugins-custom.ini.example': b'; copy me\r\n',
        'presets/plugins.Siege.ini': crlf('admin.amxx', ';adminvote.amxx', 'ts_matchmode.amxx', '; %d' % n),
        **({C + 'ts_old.cfg': b'old 1\r\n', C + 'tsm_spawns_gone.cfg': b'gone\r\n'} if n < 2 else {}),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', required=True)
    ap.add_argument('--exe')
    a = ap.parse_args()
    base = os.path.join(os.path.abspath(a.work), 'updater-custom-test')
    if os.path.isdir(base):
        shutil.rmtree(base, onerror=lambda fn, p, _e: (os.chmod(p, 0o666), fn(p)))
    TMP['TMP'] = TMP['TEMP'] = os.path.join(base, 'tmp')
    os.makedirs(TMP['TMP'])
    cmd = [os.path.abspath(a.exe)] if a.exe else [sys.executable, '-E', '-s', os.path.join(HERE, 'h9xash_updater.py')]
    repo, stage, files = (os.path.join(base, n) for n in ('repo', 'stage', 'files'))
    os.makedirs(repo)
    git(repo, 'init', '-q')

    def publish(n):
        for where in (stage, os.path.join(repo, 'H9XASH')):
            shutil.rmtree(where, ignore_errors=True)
            for rel, data in release(n).items():
                # the repository holds other line ends than the package: a version is the same all the same
                write(os.path.join(where, rel), data if where == stage else data.replace(b'\r\n', b'\n'))
        git(repo, 'add', '-A')
        git(repo, 'commit', '-q', '-m', 'release %d' % n)
        if n:
            p = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'publish_files.py'), stage, files, '--build', 'c-%d' % n,
                                '--repo', repo], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            check(p.returncode == 0 and b'WARN' not in p.stdout, 'release %d is published' % n)

    publish(0)
    publish(1)
    Gated.root = files
    srv = Server(('127.0.0.1', 0), Gated)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    url = 'http://127.0.0.1:%d/files/' % srv.server_address[1]

    def folder(name):
        inst = os.path.join(base, name, 'H9XASH')
        os.makedirs(inst, exist_ok=True)
        return inst, ['--dir', inst, '--cache', os.path.join(base, name, 'cache'), '--web-url', url, '--yes', '--no-hd', '--skip-link']

    def has(inst, rel):
        return read(os.path.join(inst, rel)).decode().replace('\r\n', '\n') if os.path.isfile(os.path.join(inst, rel)) else None

    def same(inst, rel, n):
        return read(os.path.join(inst, rel)) == release(n)[rel]

    def checked(inst, args):
        out = os.path.join(inst, 'check.json')
        updater(args + ['--check-json', out], cmd, 0, 'the menu\'s check')
        return json.load(open(out))

    def host_edits(inst, n):
        """What an owner does to release n's files; returns them as they then are."""
        mine = {
            C + 'plugins.ini': release(n)[C + 'plugins.ini'].replace(b'adminvote.amxx', b';adminvote.amxx').replace(b';stats.amxx', b'stats.amxx')
            + crlf('my_vote.amxx', 'custom/mine.amxx debug ; my own'),
            C + 'modules.ini': release(n)[C + 'modules.ini'].replace(b';mysql', b'mysql'),
            META: release(n)[META].replace(b'win32   addons\\EntMod', b';win32   addons\\EntMod') + crlf('win32 addons\\mymeta\\my_mm.dll'),
            C + 'ts_matchmode.cfg': b'tsm_rounds 99\r\n', C + 'users.ini': b'"STEAM_0:0:1" "" "abc" "ce"\r\n',
            'ts/server.cfg': b'mp_timelimit 30\r\n', C + 'ts_old.cfg': b'old mine\r\n',
            # his own files and folders, which no release has
            C + 'custom/mine.cfg': b'x 1\r\n', 'ts/addons/amxmodx/plugins/custom/mine.amxx': b'AMXX', C + 'my_own.cfg': b'y 1\r\n'}
        for rel, data in mine.items():
            write(os.path.join(inst, rel), data)
        return mine

    KEPT = [C + 'ts_matchmode.cfg', C + 'users.ini', 'ts/server.cfg', C + 'ts_old.cfg', C + 'custom/mine.cfg',
            'ts/addons/amxmodx/plugins/custom/mine.amxx', C + 'my_own.cfg']

    def after_update(inst, mine, n):
        check(all(read(os.path.join(inst, r)) == mine[r] for r in KEPT), 'every settings file he edited, and his own folders, as he left them')
        check(same(inst, C + 'plugins.ini', n), 'plugins.ini is the new release\'s')
        custom = has(inst, C + 'plugins-custom.ini') or ''
        lines = [s for s in custom.split('\n') if s and not s.startswith(';')]
        check(sorted(lines) == sorted(['stats.amxx', 'my_vote.amxx', 'custom/mine.amxx debug', 'adminvote.amxx disabled']),
              'plugins-custom.ini: his plugins, the one he switched on, the one he switched off, nothing else %r' % lines)
        meta = has(inst, META)
        check('\nwin32 addons\\mymeta\\my_mm.dll\n' in meta and '\n;win32   addons\\EntMod' in meta and '\nwin32  addons\\msscript' in meta,
              'Metamod\'s list: the new one, with his plugin on and the one he switched off still off')
        check('\nmysql\n' in '\n' + has(inst, C + 'modules.ini') and '\nhamsandwich\n' in has(inst, C + 'modules.ini'), 'the modules too')

    print('a server the updater keeps')
    inst, args = folder('kept')
    updater(args, cmd, 0, 'install release 1')
    mine = host_edits(inst, 1)
    j = checked(inst, args)
    check(j['changed'] == '0' and j['edited'] == '0' and j['removed'] == '0', 'the menu offers no repair for files he edited')
    out = updater(args, cmd, 0, 'an update with nothing new')
    check('up to date' in out and all(read(os.path.join(inst, r)) == d for r, d in mine.items()), 'nothing new: no file of his is touched')
    publish(2)
    out = updater(args + ['--check'], cmd, 0, 'look first')
    check(all(read(os.path.join(inst, r)) == d for r, d in mine.items()) and has(inst, C + 'plugins-custom.ini') is None, '--check changes nothing')
    updater(args, cmd, 0, 'update to release 2')
    after_update(inst, mine, 2)
    check(same(inst, C + 'ts_rtv.cfg', 2) and same(inst, 'ts/liblist.gam', 2), 'a settings file he did not edit is updated')
    check(has(inst, C + 'tsm_spawns_gone.cfg') == 'gone\n', 'a settings file the release dropped is not removed')
    yours = os.path.join(inst, '.h9xash-updater', 'your-configs')
    kept = [os.path.join(yours, d) for d in os.listdir(yours)]
    check(len(kept) == 1 and all(read(os.path.join(kept[0], r)) == mine[r] for r in (C + 'plugins.ini', C + 'modules.ini', META)),
          'a copy of each list as he had it')
    j = checked(inst, args)
    check(j['changed'] == '0' and j['new'] == '0', 'and the menu says it is up to date')

    print('the next updates')
    write(os.path.join(inst, C + 'plugins-custom.ini'), read(os.path.join(inst, C + 'plugins-custom.ini')) + b'later.amxx')
    custom = read(os.path.join(inst, C + 'plugins-custom.ini'))
    publish(3)
    updater(args, cmd, 0, 'update to release 3')
    check(same(inst, C + 'plugins.ini', 3) and read(os.path.join(inst, C + 'plugins-custom.ini')) == custom, 'plugins-custom.ini is not written again')
    check(all(read(os.path.join(inst, r)) == mine[r] for r in KEPT), 'his settings still his')
    updater(args + ['--repair'], cmd, 0, 'repair')
    check(all(read(os.path.join(inst, r)) == mine[r] for r in KEPT) and read(os.path.join(inst, C + 'plugins-custom.ini')) == custom, 'and after a repair')
    check('my_mm.dll' in has(inst, META) and has(inst, META).count('my_mm.dll') == 1, 'Metamod\'s list holds his plugin once')
    os.remove(os.path.join(inst, 'ts/server.cfg'))
    updater(args, cmd, 0, 'update after he deleted one')
    check(same(inst, 'ts/server.cfg', 3), 'one he deleted comes back as the release\'s')

    print('rollback')
    inst, args = folder('rollback')
    old = release(1)
    for rel, data in old.items():
        write(os.path.join(inst, rel), data)
    mine = host_edits(inst, 1)
    updater(args, cmd, 0, 'a folder from the ZIP, edited, updated to release 3')
    after_update(inst, mine, 3)
    updater(['--dir', inst, '--yes', '--rollback'], cmd, 0, 'rollback')
    check(all(read(os.path.join(inst, r)) == mine[r] for r in mine), 'every file of his back as it was')
    check(has(inst, C + 'plugins-custom.ini') is not None, 'plugins-custom.ini is his: a rollback leaves it')

    print('folders from an old ZIP, not edited')
    for n in (0, 1):
        inst, args = folder('zip%d' % n)
        for rel, data in release(n).items():
            write(os.path.join(inst, rel), data)
        updater(args, cmd, 0, 'release %d, never edited' % n)
        check(all(same(inst, r, 3) for r in release(3)) and has(inst, C + 'plugins-custom.ini') is None, 'everything is the new release\'s, no plugins-custom.ini')

    print('a preset in place')
    inst, args = folder('preset')
    for rel, data in release(1).items():
        write(os.path.join(inst, rel), data)
    write(os.path.join(inst, C + 'plugins.ini'), release(1)['presets/plugins.Siege.ini'])
    updater(args, cmd, 0, 'a shipped preset\'s plugins.ini')
    check(same(inst, C + 'plugins.ini', 3) and has(inst, C + 'plugins-custom.ini') is None, 'what a preset switches off is not taken for the host\'s doing')
    srv.shutdown()
    print()
    print('FAILED: %d' % len(t.FAILS) if t.FAILS else 'ALL PASSED')
    return 1 if t.FAILS else 0


if __name__ == '__main__':
    sys.exit(main())
