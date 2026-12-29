#!/usr/bin/env python3
"""stock_config_check.py -- the settings a new player starts with, checked.

config.stock.cfg is the one file that holds them: the engine runs it while there is no config.cfg
(xash3d-h9-patches/patches/engine-h9-stockcfg.patch). Checked here:
  - H9XASH's copies are the overlay's (the overlay is the source)
  - gfx/shell/kb_def.lst, which "reset keys" under Options, Controls reads, has the stock binds
  - every key the game shipped with is there, and no key twice
  - userconfig.cfg, which runs at every start, sets nothing a player changes in the menus
  - no launcher makes config.cfg

    py -3 tools/stock_config_check.py            exit 1 when something is wrong
    py -3 tools/stock_config_check.py --write    H9XASH's copies and both kb_def.lst made again
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OVERLAY = os.path.join(ROOT, 'xash3d-h9-patches', 'overlay')
H9XASH = os.path.join(ROOT, 'H9XASH')
STOCK, USER, KEYS = 'ts/config.stock.cfg', 'ts/userconfig.cfg', 'ts/gfx/shell/kb_def.lst'
LAUNCHERS = ('h9xash.bat', 'h9xash.sh')
# what a player changes in the menus or the console, and what a new one starts with
STARTS = {'volume': '0.060', 'MP3Volume': '0.060', 'hud_r': '190', 'hud_g': '160', 'hud_b': '255', 'con_color': '190 140 255'}
MUST = {'w': '+forward', 'a': '+moveleft', 's': '+back', 'd': '+moveright', 'e': '+use', 'l': 'impulse 100', 'm': 'arp_menu',
        'i': 'cl_h9_inventory', 'y': 'messagemode', 'u': 'messagemode2', '1': 'slot1', '0': 'slot10', 'SPACE': '+jump', 'MOUSE1': '+attack'}


def read(base, rel):
    with open(os.path.join(base, *rel.split('/')), 'rb') as f:
        return f.read()


def same(a, b):
    # a checkout on Linux has other line ends
    return a.replace(b'\r\n', b'\n') == b.replace(b'\r\n', b'\n')


def binds(text):
    return re.findall(r'^bind "([^"]+)" "([^"]*)"\s*$', text, re.M)


def values(text):
    return dict(re.findall(r'^(\w+)[ \t]+"([^"]*)"\s*$', text, re.M))


def key_list(stock):
    lines = ['// The keys "reset keys" (Options, Controls) puts back: the binds of config.stock.cfg.',
             '// Made by tools/stock_config_check.py --write, not by hand.']
    # the menu reads \\ as the backslash key
    lines += ['"%s"\t"%s"' % (key.replace('\\', '\\\\'), cmd) for key, cmd in binds(stock)]
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


def problems():
    bad = []
    stock = read(OVERLAY, STOCK).decode('ascii').replace('\r\n', '\n')
    user = read(OVERLAY, USER).decode('ascii').replace('\r\n', '\n')
    for rel in (STOCK, USER) + LAUNCHERS:
        if not same(read(OVERLAY, rel), read(H9XASH, rel)):
            bad.append('H9XASH/%s is not the overlay\'s' % rel)
    for base in (OVERLAY, H9XASH):
        path = os.path.join(base, *KEYS.split('/'))
        if not os.path.isfile(path) or not same(read(base, KEYS), key_list(stock)):
            bad.append('%s does not have the binds of config.stock.cfg' % os.path.relpath(path, ROOT))
    keys = [k for k, _c in binds(stock)]
    for k in sorted(set(k for k in keys if keys.count(k) > 1)):
        bad.append('config.stock.cfg binds %s twice' % k)
    for k, c in MUST.items():
        if dict(binds(stock)).get(k) != c:
            bad.append('config.stock.cfg: %s is not bound to %s' % (k, c))
    for name, want in STARTS.items():
        if values(stock).get(name) != want:
            bad.append('config.stock.cfg: %s is not "%s"' % (name, want))
        if re.search(r'^\s*%s\b' % name, user, re.M | re.I):
            bad.append('userconfig.cfg sets %s at every start: a player\'s own choice is lost' % name)
    if stock.rstrip('\n').split('\n')[-1] != 'exec userconfig.cfg':
        bad.append('config.stock.cfg does not end with exec userconfig.cfg')
    for name in LAUNCHERS:
        if b'config.stock.cfg' in read(OVERLAY, name):
            bad.append('%s copies config.stock.cfg: the engine runs it itself' % name)
    return bad


def main():
    if '--write' in sys.argv[1:]:
        for rel in (STOCK, USER) + LAUNCHERS:
            with open(os.path.join(H9XASH, *rel.split('/')), 'wb') as f:
                f.write(read(OVERLAY, rel))
        stock = read(OVERLAY, STOCK).decode('ascii').replace('\r\n', '\n')
        for base in (OVERLAY, H9XASH):
            with open(os.path.join(base, *KEYS.split('/')), 'wb') as f:
                f.write(key_list(stock))
    bad = problems()
    for line in bad:
        print('[FAIL] ' + line)
    if not bad:
        print('stock config: everything is in order')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
