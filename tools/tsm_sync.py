"""tsm_sync.py -- is the TSM work area in step with the git copy, the source of truth? With --apply, bring it into step.

For every file git tracks under the folders both trees share, the TSM copy is:
  same      byte-identical, or identical but for line endings
  missing   not in TSM                      -> copied by --apply
  older     differs, TSM's copy is older    -> copied by --apply
  newer     differs, TSM's copy is newer    -> never copied: work in TSM not exported yet; export it, or look at it by hand
What the game writes for itself (bot profiles, .rld, settings.scr, user.scr, maps.lst, the tags data, the HTTP certificate cache), the
folders TSM builds in (emsdk, xash3d-fwgs, webclient-build, ...) and docs\\COMMANDS.txt (TSM keeps its master at its root) are left out.

The Steam install (--steam, default D:\\SteamLibrary\\steamapps\\common\\Half-Life) is a master too: build.bat copies its addons and rcbot
files over TSM's H9XASH. Every file git tracks under H9XASH\\ that the Steam install also has (H9XASH\\<path> = <steam>\\<path>) is compared
the same way; an older Steam copy is copied over by --apply. Steam is not a mirror: what it does not have is never added.

  python tools\\tsm_sync.py [--tsm D:\\Downloads\\TSM] [--steam <Half-Life folder>] [--apply] [--skip <path prefix>]... [--quiet]

The lists go to %TEMP%\\tsm_sync_report.txt. Exit code: how many files are missing, older or newer after the run (0: in step).
build.bat runs it after a build (tools\\mirror-check.ps1), and deploy-vps.ps1 runs it before a deploy and stops when it is not 0.
"""
import os, sys, subprocess, shutil, tempfile

G = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
args = sys.argv[1:]
T = args[args.index('--tsm') + 1] if '--tsm' in args else r'D:\Downloads\TSM'
STEAM = args[args.index('--steam') + 1] if '--steam' in args else r'D:\SteamLibrary\steamapps\common\Half-Life'
apply = '--apply' in args
quiet = '--quiet' in args
skips = [args[i + 1].replace('/', '\\').lower() for i, a in enumerate(args) if a == '--skip']

SKIP_TOP = {'emsdk', 'xash3d-fwgs', 'webclient-build', 'webassembly-patch', 'decompile_dll', 'h9web', 'havoc9.org', 'netlify', 'original.zip', 'vgui.dll'}
RUNTIME = ('/botprofiles/', '.rld', '/settings.scr', '/user.scr', '/maps.lst', 'arp_h9_tags.txt', 'cacert.pem', 'docs/commands.txt')

if not os.path.isdir(T):
    print('tsm_sync: %s is not there, nothing compared' % T)
    sys.exit(0)

shared = sorted(set(os.listdir(G)) & set(os.listdir(T)))
tops = [s for s in shared if s not in SKIP_TOP and not s.startswith('.')]
out = subprocess.run(['git', '-C', G, 'ls-files', '-z', '--'] + tops, capture_output=True).stdout.decode('utf-8', 'replace').split('\0')
files = [f.replace('/', '\\') for f in out if f]


def norm(b):
    return b.replace(b'\r\n', b'\n')


# what build.bat takes from the Steam install into H9XASH: the addons (AMX Mod X, Metamod, RCBot's TS part) and RCBot's own folder. The rest of
# H9XASH differs from Steam on purpose (H9's own sounds, skies and models in the place of Half-Life's and TS's) and is never compared there.
STEAM_PARTS = ('h9xash\\ts\\addons\\', 'h9xash\\rcbot\\')


def steam_path(rel):
    """The Steam install's copy of an H9XASH file build.bat takes from it, or None"""
    if not os.path.isdir(STEAM) or not rel.lower().startswith(STEAM_PARTS):
        return None
    return os.path.join(STEAM, rel[len('H9XASH\\'):])


def survey():
    res = {'same': [], 'missing': [], 'older': [], 'newer': [], 'skipped': []}
    for rel in files:
        low = rel.lower().replace('\\', '/')
        if any(rel.lower().startswith(s) for s in skips) or any(r in low for r in RUNTIME):
            res['skipped'].append(rel)
            continue
        g = os.path.join(G, rel)
        if not os.path.isfile(g):
            continue
        # the Steam install's copy, where it has one
        s = steam_path(rel)
        if s and os.path.isfile(s):
            bg, bs = open(g, 'rb').read(), open(s, 'rb').read()
            if bg != bs and norm(bg) != norm(bs):
                res['newer' if os.path.getmtime(s) > os.path.getmtime(g) else 'older'].append('steam:' + rel)
        t = os.path.join(T, rel)
        if not os.path.isfile(t):
            res['missing'].append(rel)
            continue
        bg = open(g, 'rb').read()
        bt = open(t, 'rb').read()
        if bg == bt or norm(bg) == norm(bt):
            res['same'].append(rel)
            continue
        res['newer' if os.path.getmtime(t) > os.path.getmtime(g) else 'older'].append(rel)
    return res


res = survey()
if apply:
    n = 0
    for rel in res['missing'] + res['older']:
        if rel.startswith('steam:'):
            src = os.path.join(G, rel[6:])
            t = steam_path(rel[6:])
        else:
            src = os.path.join(G, rel)
            t = os.path.join(T, rel)
        os.makedirs(os.path.dirname(t), exist_ok=True)
        shutil.copy2(src, t)
        n += 1
    print('tsm_sync: copied %d files from the git copy into TSM' % n)
    res = survey()

report = os.path.join(tempfile.gettempdir(), 'tsm_sync_report.txt')
with open(report, 'w', encoding='utf-8') as f:
    for k in ('missing', 'older', 'newer'):
        f.write('== %s (%d)\n' % (k, len(res[k])))
        for r in res[k]:
            f.write('  ' + r + '\n')

bad = len(res['missing']) + len(res['older']) + len(res['newer'])
if bad == 0:
    print('tsm_sync: %d tracked files, TSM is in step with the git copy' % len(files))
else:
    print('tsm_sync: TSM is NOT in step with the git copy: %d missing, %d older, %d newer (lists in %s)'
          % (len(res['missing']), len(res['older']), len(res['newer']), report))
    if not quiet:
        for k in ('missing', 'older', 'newer'):
            for r in res[k][:15]:
                print('  [%s] %s' % (k, r))
    if res['missing'] or res['older']:
        print('  python tools\\tsm_sync.py --apply  brings the missing and older ones over from the git copy')
    if res['newer']:
        print('  the newer ones are work in TSM not exported yet: export it, or look at each by hand')
sys.exit(min(bad, 250))
