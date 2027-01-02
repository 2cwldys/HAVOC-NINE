#!/usr/bin/env python3
# H9XASH-Updater: installs H9XASH, H9's client for The Specialists on Xash3D FWGS, into a folder and
# keeps it up to date, downloading and copying only the files that changed: from havoc9.org's
# files/ (the build stage-h9xash.ps1 publishes there), or for developers from the HAVOC-NINE git
# repository, or from the published H9XASH.zip.
#
#   H9XASH-Updater.exe            asks for the folder, offers the account link on first run, updates
#   H9XASH-Updater.exe --help     every option
#
# README_UPDATER.txt beside this file says what it does, what it never touches, and how build.cmd
# makes dist\H9XASH-Updater.exe from it. Python 3 standard library only.

import argparse
import configparser
import ctypes
import gzip
import hashlib
import http.client
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import time
import traceback
import urllib.error
import urllib.request
import zipfile

import h9color
import h9link
import h9mods
import h9tls
from h9color import paint

VERSION = '1.3.0'
WEB_URL = 'https://havoc9.org/files/'
REPO_URL = 'https://github.com/2cwldys/HAVOC-NINE.git'
BRANCH = 'main'
ZIP_URL = 'https://havoc9.org/downloads/H9XASH.zip'
GIT_FOR_WINDOWS = 'https://git-scm.com/download/win'
GIT_LFS_SITE = 'https://git-lfs.com'
GAME_EXE = 'HAVOC 9.exe'
STATE_DIR = '.h9xash-updater'
USER_AGENT = 'H9XASH-Updater/' + VERSION
# What the site's files/ answers to (stage-h9xash.ps1 publishes them, the server's rule hides them):
# without this header and this User-Agent, every address there is a 404.
WEB_HEADERS = {'User-Agent': USER_AGENT, 'X-H9-Updater': '1'}
LFS_POINTER = b'version https://git-lfs.github.com/spec/v1'
HEX64 = re.compile(r'^[0-9a-f]{64}$')

# What the git cache checks out: H9XASH itself, plus the few repo files the updater reads (the
# release's own build number, the packer's rules, the stock networking.ini and terms_seen.ini a new
# install starts from).
SPARSE_PATTERNS = ['/.gitattributes', '/H9XASH/', '/VERSION.txt', '/stage-h9xash.ps1',
                   '/xash3d-h9-patches/overlay/networking.ini', '/xash3d-h9-patches/overlay/terms_seen.ini']


class UpdaterError(Exception):
    pass


# ---- player files ------------------------------------------------------------------------------
# The rules stage-h9xash.ps1 (repo root) packs the client ZIP by: everything they leave out belongs
# to one player or one server and is never installed, overwritten, removed or rolled back here.
# The release's own stage-h9xash.ps1 is read too, and whatever it adds joins these lists.

SKIP_DIR_NAMES = ['logs', 'save', 'screenshots', 'scrshots', 'ts_downloads', 'ts_mods', 'downloads',
                  '.fontcache', 'userconfig.d', '__pycache__', '.venv', 'venv', '.git', 'node_modules',
                  'drive_c', 'dosdevices', STATE_DIR]
SKIP_DIR_PATHS = ['presets\\backup', 'ts\\addons\\amxmodx\\configs\\custom', 'ts\\addons\\amxmodx\\plugins\\custom', 'ts\\addons\\amxmodx\\data\\vault', 'ts\\addons\\amxmodx\\data\\sqlite3', 'webview2\\data',
                  'webview2\\runtime']
RECREATE_DIRS = ['ts\\addons\\amxmodx\\data\\vault', 'ts\\addons\\amxmodx\\data\\sqlite3', 'ts\\addons\\amxmodx\\logs']
SKIP_NAMES = ['console_history.txt', 'history_servers.lst', 'favorite_servers.lst', 'xashcomm.lst',
              'user_id.ini', 'device_id.ini', '.xash_id',
              'config.cfg', 'video.cfg', 'opengl.cfg', 'custom.hpk', 'voice_ban.dt', 'tempdecal.wad',
              'tsstats.dat', 'vault.ini', 'bot_playerids.ini',
              'ts_advertise.cfg', 'ts_advertise_local.cfg', 'h9_presence.cfg',
              'listip.cfg', 'banned.cfg', 'mail.env', 'accounts.json', 'networking.ini', 'terms_seen.ini',
              'updater.ini', 'needs_hd.ini',
              'thumbs.db', 'desktop.ini', '.ds_store',
              '.gitattributes', 'system.reg', 'user.reg', 'userdef.reg', '.update-timestamp',
              # Legacy Roleplay: H9_RpMode.amxx's plugin list and the server owner's own files in configs\arp-legacy
              'plugins-arp.ini', 'custom.cfg', 'custom.ini', 'plugins-custom.ini']
SKIP_EXT = ['.log', '.pid', '.tmp', '.new', '.orig', '.rej', '.dmp', '.mdmp', '.dem', '.env', '.key', '.sav', '.h9old']
SKIP_PATTERNS = [r'\.bak($|[._-])', r'_resolved\.cfg$', r'^user_id\.ini', r'^device_id\.ini',
                 r'^h9_presence.*\.(key|cfg\.bak.*)$', r'downloadstsm', r'\.(sq3|sqlite3?|db)(-journal|-wal|-shm)?$']

_PS_LIST = re.compile(r'^[ \t]*\$(SkipDirNames|SkipDirPaths|SkipNames|SkipExt|SkipPatterns)[ \t]*\+?=[ \t]*@\(',
                      re.M | re.I)


def _ps_strings(text, pos):
    """The single-quoted strings of a PowerShell @( ... ) list that starts at pos, or None."""
    out, i, n = [], pos, len(text)
    while i < n:
        c = text[i]
        if c == "'":
            j, buf = i + 1, []
            while j < n:
                if text[j] == "'":
                    if j + 1 < n and text[j + 1] == "'":
                        buf.append("'")
                        j += 2
                        continue
                    break
                buf.append(text[j])
                j += 1
            out.append(''.join(buf))
            i = j + 1
        elif c == ')':
            return out
        elif c == '#':
            nl = text.find('\n', i)
            i = n if nl < 0 else nl
        elif c in ' \t\r\n,':
            i += 1
        else:
            return None
    return None


def dotnet_ext(leaf):
    """The extension as .NET's Path.GetExtension gives it: '.env' for '.env', '' for 'name.'."""
    i = leaf.rfind('.')
    if i < 0 or i == len(leaf) - 1:
        return ''
    return leaf[i:]


class Rules:
    def __init__(self):
        self.dir_names = set(SKIP_DIR_NAMES)
        self.dir_paths = list(SKIP_DIR_PATHS)
        self.names = set(SKIP_NAMES) | set(n.lower() for n in h9link.PLAYER_FILES)
        self.exts = set(SKIP_EXT)
        self.patterns = [re.compile(p, re.I) for p in SKIP_PATTERNS]
        self.added = 0

    def add_from_stage_script(self, text):
        known = set(p.pattern for p in self.patterns)
        for m in _PS_LIST.finditer(text):
            values = _ps_strings(text, m.end())
            if not values:
                continue
            which = m.group(1).lower()
            for v in values:
                low = v.lower()
                if which == 'skipdirnames' and low not in self.dir_names:
                    self.dir_names.add(low)
                elif which == 'skipdirpaths' and low.replace('/', '\\') not in self.dir_paths:
                    self.dir_paths.append(low.replace('/', '\\'))
                elif which == 'skipnames' and low not in self.names:
                    self.names.add(low)
                elif which == 'skipext' and low not in self.exts:
                    self.exts.add(low)
                elif which == 'skippatterns' and v not in known:
                    try:
                        self.patterns.append(re.compile(v, re.I))
                        known.add(v)
                    except re.error:
                        continue
                else:
                    continue
                self.added += 1

    def skip_reason(self, rel, is_dir=False):
        low = rel.replace('/', '\\').lower()
        parts = low.split('\\')
        for d in self.dir_paths:
            if low == d or low.startswith(d + '\\'):
                return 'folder ' + d
        for part in (parts if is_dir else parts[:-1]):
            if part in self.dir_names:
                return 'folder ' + part
        if is_dir:
            return None
        leaf = parts[-1]
        if leaf in self.names:
            return "a player's, a server's or a secret file"
        ext = dotnet_ext(leaf)
        if ext in self.exts:
            return ext + ' file'
        for rx in self.patterns:
            if rx.search(leaf):
                return 'matches ' + rx.pattern
        return None


# ---- small helpers -----------------------------------------------------------------------------

def xp(path):
    """path in the form Windows file calls take past 260 characters."""
    if os.name != 'nt':
        return path
    path = os.path.abspath(path)
    if path.startswith('\\\\?\\'):
        return path
    if path.startswith('\\\\'):
        return '\\\\?\\UNC\\' + path[2:]
    return '\\\\?\\' + path


def native(rel):
    return rel.replace('/', os.sep)


def sha256_file(path):
    h = hashlib.sha256()
    with open(xp(path), 'rb') as f:
        while True:
            b = f.read(1 << 20)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def bar(done, total, width=22):
    """A plain ASCII meter: [#####-----]. No block characters, so it survives any code page."""
    if total <= 0:
        return '[' + '-' * width + ']'
    filled = min(width, max(0, done * width // total))
    return '[' + '#' * filled + '-' * (width - filled) + ']'


def mb(n):
    return '%.0f MB' % (n / 1048576.0) if n >= 1048576 else '%.1f MB' % (n / 1048576.0)


def load_json(path):
    try:
        with open(xp(path), 'r', encoding='utf-8') as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def save_json(path, data):
    """Writes path through a temporary name, so a crash leaves the old file or the new one."""
    tmp = path + '.tmp'
    with open(xp(tmp), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.flush()
        os.fsync(f.fileno())
    os.replace(xp(tmp), xp(path))


def rmtree(path):
    def onerr(func, p, _exc):
        try:
            os.chmod(p, stat.S_IWRITE)
            func(p)
        except OSError:
            pass
    if os.path.isdir(xp(path)):
        shutil.rmtree(xp(path), onerror=onerr)


def exe_dir():
    if getattr(sys, 'frozen', False):
        return os.path.dirname(os.path.abspath(sys.executable))
    return os.path.dirname(os.path.abspath(__file__))


# A running program's own file cannot be overwritten on Windows, but it can be renamed. When this program updates its own file
# in the folder it runs from (updater\h9xash-update.exe, the copy every update keeps current, which the menu's Update Game
# button runs), the running one is renamed to <name>.h9old first; the next run deletes it. H9XASH-Updater.exe at the top of
# the folder is never in an update (stage-h9xash.ps1 leaves it out by name), so an older updater never meets its own file.
ASIDE = '.h9old'
MANAGED = os.path.join('updater', 'h9xash-update.exe')


def own_exe():
    """This program's own file when it runs as the built H9XASH-Updater, else None (the .py: python runs it)."""
    if getattr(sys, 'frozen', False):
        return os.path.normcase(os.path.abspath(sys.executable))
    return None


def sweep_aside(install):
    """Deletes what an earlier update renamed aside (ASIDE), at the top of the folder and beside the managed copy, now that
    it is not running."""
    for folder in (install, os.path.join(install, os.path.dirname(MANAGED))):
        try:
            names = os.listdir(xp(folder))
        except OSError:
            continue
        for name in names:
            if name.lower().endswith(ASIDE):
                try:
                    os.remove(xp(os.path.join(folder, name)))
                except OSError:
                    pass


def exe_name():
    """What to call this program back to the person running it.

    The Windows build is H9XASH-Updater.exe and the Linux one is ./H9XASH-Updater, so a message
    with the name written into it is wrong on one of them. Take it from what is actually running.
    """
    if getattr(sys, 'frozen', False):
        base = os.path.basename(sys.executable)
        return base if os.name == 'nt' else './' + base
    return 'python3 ' + os.path.basename(os.path.abspath(__file__))


def looks_like_h9xash(path):
    return os.path.isfile(os.path.join(path, GAME_EXE)) or os.path.isdir(os.path.join(path, 'ts'))


class Progress:
    """One console line that rewrites itself at most four times a second."""

    def __init__(self, label):
        self.label = label
        self.last = 0.0
        self.shown = False
        self.tty = sys.stdout is not None and sys.stdout.isatty()

    def update(self, text, force=False):
        now = time.monotonic()
        if self.tty and (force or now - self.last >= 0.25):
            self.last = now
            line = '  %s: %s' % (self.label, text)
            width = len(h9color.plain(line))
            if width > 110:                     # too long: cut the plain text, colour codes and all
                line, width = h9color.plain(line)[:110], 110
            sys.stdout.write('\r' + line + ' ' * (110 - width))
            sys.stdout.flush()
            self.shown = True

    def done(self, text=None, style=None):
        if text is not None:
            self.update(paint(text, style) if style else text, force=True)
        if self.shown:
            sys.stdout.write('\n')
            sys.stdout.flush()


class Log:
    """Console output, and a dated copy of it in the install's updater.log."""

    def __init__(self):
        self.f = None
        self.pending = []

    def attach(self, path):
        try:
            if os.path.isfile(path) and os.path.getsize(path) > 4 * 1048576:
                os.replace(path, path + '.1')
            self.f = open(path, 'a', encoding='utf-8')
        except OSError as e:
            print('  (no log file: %s)' % e)
            return
        self.f.write('\n')
        for line in self.pending:
            self.f.write(line + '\n')
        self.f.flush()
        self.pending = []

    def note(self, text):
        line = time.strftime('%Y-%m-%d %H:%M:%S  ') + h9color.plain(text)
        if self.f:
            self.f.write(line + '\n')
            self.f.flush()
        else:
            self.pending.append(line)

    def say(self, text='', style=None):
        """A line on the console (in `style` when colour is on) and in updater.log (always plain)."""
        print(paint(text, style) if style else text, flush=True)
        self.note(text)

    def close(self):
        if self.f:
            self.f.close()
            self.f = None


LOG = Log()


# ---- processes and the folder lock -------------------------------------------------------------

def _k32():
    from ctypes import wintypes
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    k32.OpenProcess.restype = wintypes.HANDLE
    k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    k32.CloseHandle.argtypes = [wintypes.HANDLE]
    k32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR,
                                               ctypes.POINTER(wintypes.DWORD)]
    k32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    k32.K32EnumProcesses.argtypes = [ctypes.POINTER(wintypes.DWORD), wintypes.DWORD,
                                     ctypes.POINTER(wintypes.DWORD)]
    return k32, wintypes


def processes_in(folder):
    """(pid, program path) of each running program whose file is inside folder, this one aside."""
    if os.name != 'nt':
        return []
    k32, wt = _k32()
    size = 4096
    while True:
        arr = (wt.DWORD * size)()
        needed = wt.DWORD()
        if not k32.K32EnumProcesses(arr, ctypes.sizeof(arr), ctypes.byref(needed)):
            return []
        if needed.value < ctypes.sizeof(arr):
            break
        size *= 2
    base = os.path.normcase(os.path.realpath(folder)).rstrip('\\') + '\\'
    mine = {os.getpid(), os.getppid()}
    found = []
    for pid in arr[:needed.value // 4]:
        if not pid or pid in mine:
            continue
        h = k32.OpenProcess(0x1000, False, pid)
        if not h:
            continue
        try:
            buf = ctypes.create_unicode_buffer(32768)
            n = wt.DWORD(32768)
            if k32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n)):
                if os.path.normcase(buf.value).startswith(base):
                    found.append((pid, buf.value))
        finally:
            k32.CloseHandle(h)
    return found


def pid_alive(pid):
    if os.name != 'nt':
        return False
    k32, wt = _k32()
    h = k32.OpenProcess(0x1000, False, pid)
    if not h:
        return False
    try:
        code = wt.DWORD()
        return bool(k32.GetExitCodeProcess(h, ctypes.byref(code))) and code.value == 259
    finally:
        k32.CloseHandle(h)


def refuse_if_running(install):
    running = processes_in(install)
    if running:
        names = sorted(set(os.path.basename(p) for _, p in running))
        raise UpdaterError('%s is running from this folder (%s). Close it, then run the updater again.'
                           % (' and '.join(names), install))


class FolderLock:
    def __init__(self, state):
        self.path = os.path.join(state, 'lock')
        self.held = False

    def __enter__(self):
        for _ in range(2):
            try:
                fd = os.open(self.path, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
                os.write(fd, str(os.getpid()).encode('ascii'))
                os.close(fd)
                self.held = True
                return self
            except FileExistsError:
                try:
                    with open(self.path, 'r') as f:
                        pid = int(f.read().strip() or '0')
                except (OSError, ValueError):
                    pid = 0
                if pid and pid_alive(pid):
                    raise UpdaterError('another H9XASH-Updater (pid %d) is working on this folder. If none '
                                       'is open, delete %s and try again.' % (pid, self.path))
                os.remove(self.path)
        raise UpdaterError('cannot take the lock ' + self.path)

    def __exit__(self, *exc):
        if self.held:
            try:
                os.remove(self.path)
            except OSError:
                pass


# ---- the release, from git ---------------------------------------------------------------------

def find_git():
    git = shutil.which('git')
    if not git and os.name == 'nt':
        for base in (os.environ.get('ProgramFiles'), os.environ.get('ProgramW6432'),
                     os.environ.get('LOCALAPPDATA') and os.path.join(os.environ['LOCALAPPDATA'], 'Programs')):
            if base and os.path.isfile(os.path.join(base, 'Git', 'cmd', 'git.exe')):
                git = os.path.join(base, 'Git', 'cmd', 'git.exe')
                break
    return git


def git_env():
    env = dict(os.environ)
    for k in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE', 'GIT_LFS_SKIP_SMUDGE', 'GIT_CEILING_DIRECTORIES'):
        env.pop(k, None)
    env['GIT_TERMINAL_PROMPT'] = '0'
    env['GCM_INTERACTIVE'] = 'never'
    return env


def git_tools():
    """(git.exe, None) when git and Git LFS both work, else (git.exe or None, what is missing)."""
    git = find_git()
    if not git:
        return None, 'Git is not installed'
    try:
        p = subprocess.run([git, 'lfs', 'version'], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, env=git_env(), timeout=60)
        if p.returncode == 0 and b'git-lfs' in p.stdout:
            return git, None
    except (OSError, subprocess.SubprocessError):
        pass
    return git, 'Git LFS is not installed (git is, at %s)' % git


class Source:
    """Where a release comes from. git and zip give a folder holding the release (root); web gives
    the manifest, and fetches only the files an update needs."""
    kind = ''
    root = None
    known = {}  # the settings files H9 shipped before (publish_files.py, known_configs); only the web release says

    def stage_script(self):
        return None

    def seeds(self):
        return list(SEEDS)

    def seed_sources(self, rel):
        return []

    def local_path(self, rel, sha):
        return os.path.join(self.root, rel)

    def fetch(self, items):
        pass

    def cleanup(self):
        pass

    def finish(self):
        pass


class GitSource(Source):
    kind = 'git'

    def __init__(self, git, cache, url, branch):
        self.git = git
        self.dir = os.path.join(cache, 'git')
        self.url = url
        self.branch = branch
        self.info = {}

    @property
    def root(self):
        return os.path.join(self.dir, 'H9XASH')

    def run(self, args, show=False, check=True):
        cmd = [self.git, '-C', self.dir] + args
        LOG.note('git ' + ' '.join(args))
        if show:
            p = subprocess.run(cmd, env=git_env(), stdin=subprocess.DEVNULL)
            out = ''
        else:
            p = subprocess.run(cmd, env=git_env(), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
            out = p.stdout.decode('utf-8', 'replace').strip()
            if out:
                LOG.note('  ' + out.replace('\n', '\n  '))
        if check and p.returncode != 0:
            last = out.splitlines()[-1] if out else 'see the messages above'
            raise UpdaterError('git %s failed (exit %d): %s' % (args[0], p.returncode, last))
        return out

    def sync(self):
        first = not os.path.isdir(os.path.join(self.dir, '.git'))
        if first:
            os.makedirs(self.dir, exist_ok=True)
            self.run(['init', '-q'])
        b = self.branch
        # A shallow partial clone, so only H9XASH's files are downloaded, with the LFS filter set
        # here rather than in the player's own git settings. Line ends as a Windows checkout has them.
        for key, value in (('core.repositoryformatversion', '1'), ('extensions.partialClone', 'origin'),
                           ('core.sparseCheckout', 'true'), ('core.longpaths', 'true'),
                           ('core.autocrlf', 'true'), ('core.safecrlf', 'false'), ('gc.auto', '0'),
                           ('protocol.version', '2'),
                           ('filter.lfs.process', 'git-lfs filter-process'),
                           ('filter.lfs.smudge', 'git-lfs smudge -- %f'),
                           ('filter.lfs.clean', 'git-lfs clean -- %f'), ('filter.lfs.required', 'true'),
                           ('remote.origin.url', self.url),
                           ('remote.origin.fetch', '+refs/heads/%s:refs/remotes/origin/%s' % (b, b)),
                           ('remote.origin.promisor', 'true'),
                           ('remote.origin.partialclonefilter', 'blob:none')):
            self.run(['config', key, value])
        sparse = os.path.join(self.dir, '.git', 'info', 'sparse-checkout')
        want = '\n'.join(SPARSE_PATTERNS) + '\n'
        try:
            with open(sparse, 'r', encoding='utf-8') as f:
                changed = f.read() != want
        except OSError:
            changed = True
        if changed:
            os.makedirs(os.path.dirname(sparse), exist_ok=True)
            with open(sparse, 'w', encoding='utf-8', newline='\n') as f:
                f.write(want)
        LOG.say('Downloading the latest H9XASH from %s (%s)...' % (self.url, b))
        self.run(['fetch', '--depth', '1', '--filter=blob:none', '--no-tags', '--progress', 'origin',
                  '+refs/heads/%s:refs/remotes/origin/%s' % (b, b)], show=True)
        LOG.say('Updating the download cache (Git LFS fetches the maps, models and archives)...')
        self.run(['checkout', '--force', '-B', b, 'refs/remotes/origin/' + b], show=True)
        if changed and not first:
            self.run(['read-tree', '-mu', 'HEAD'], show=True)
        line = self.run(['log', '-1', '--format=%H %ct'])
        commit, when = line.split()[:2]
        self.info = {'kind': 'git', 'url': self.url, 'branch': b, 'commit': commit,
                     'date': time.strftime('%Y-%m-%d %H:%M', time.localtime(int(when))),
                     'build': read_build(os.path.join(self.dir, 'VERSION.txt'))}
        if not os.path.isdir(os.path.join(self.root, 'ts')):
            raise UpdaterError('the repository has no H9XASH\\ts folder at %s' % commit[:10])
        return self.root

    def repair_pointers(self, rels):
        """Checks out again the files that are still Git LFS pointers, so LFS fetches them."""
        paths = ['H9XASH/' + r.replace('\\', '/') for r in rels]
        for p in paths:
            try:
                os.remove(xp(os.path.join(self.dir, native(p))))
            except OSError:
                pass
        for i in range(0, len(paths), 40):
            self.run(['checkout', '--force', 'HEAD', '--'] + paths[i:i + 40], show=True)

    def describe(self):
        i = self.info
        return 'git %s (%s)%s' % (i['commit'][:10], i['date'], ', build ' + i['build'] if i.get('build') else '')

    def stage_script(self):
        return os.path.join(self.dir, 'stage-h9xash.ps1')

    def seed_sources(self, rel):
        if rel.lower() in ('networking.ini', 'terms_seen.ini'):
            return [os.path.join(self.dir, 'xash3d-h9-patches', 'overlay', rel.lower())]
        return []

    def cleanup(self):
        # The working tree holds every LFS file already, so git-lfs's own copies only take space.
        # A later checkout fetches what it needs again.
        rmtree(os.path.join(self.dir, '.git', 'lfs', 'objects'))


def read_build(path):
    try:
        with open(path, 'r', encoding='latin-1') as f:
            for line in f:
                m = re.match(r'\s*Build:\s*(\S+)', line)
                if m:
                    return m.group(1)
    except OSError:
        pass
    return ''


# ---- the release, from the published ZIP -------------------------------------------------------

class ZipSource(Source):
    kind = 'zip'

    def __init__(self, cache, url):
        self.dir = os.path.join(cache, 'zip')
        self.url = url
        self.info = {}
        self.extract = os.path.join(self.dir, 'extract')

    @property
    def root(self):
        if os.path.isdir(os.path.join(self.extract, 'H9XASH', 'ts')):
            return os.path.join(self.extract, 'H9XASH')
        return self.extract

    def sync(self):
        os.makedirs(self.dir, exist_ok=True)
        meta_path = os.path.join(self.dir, 'source.json')
        meta = load_json(meta_path) or {}
        have = bool(meta.get('complete')) and os.path.isdir(self.extract)
        headers = {'User-Agent': USER_AGENT}
        if have and meta.get('etag'):
            headers['If-None-Match'] = meta['etag']
        if have and meta.get('last_modified'):
            headers['If-Modified-Since'] = meta['last_modified']
        LOG.say('Checking %s ...' % self.url)
        try:
            resp = h9tls.urlopen(urllib.request.Request(self.url, headers=headers), 60)
        except urllib.error.HTTPError as e:
            if e.code == 304 and have:
                return self._done(meta, 'unchanged since the last download')
            raise UpdaterError('%s answered %d %s' % (self.url, e.code, e.reason))
        except (urllib.error.URLError, OSError) as e:
            raise UpdaterError('cannot reach %s: %s' % (self.url, getattr(e, 'reason', e)))
        part = os.path.join(self.dir, 'H9XASH.zip.part')
        with resp:
            etag, modified = resp.headers.get('ETag'), resp.headers.get('Last-Modified')
            if have and ((etag and etag == meta.get('etag')) or (not etag and modified and modified == meta.get('last_modified'))):
                return self._done(meta, 'unchanged since the last download')
            length = int(resp.headers.get('Content-Length') or 0)
            h, got = hashlib.sha256(), 0
            prog = Progress('downloading H9XASH.zip')
            with open(part, 'wb') as f:
                while True:
                    chunk = resp.read(1 << 20)
                    if not chunk:
                        break
                    f.write(chunk)
                    h.update(chunk)
                    got += len(chunk)
                    prog.update('%s of %s' % (mb(got), mb(length) if length else '?'))
            prog.done('%s' % mb(got))
        if length and got != length:
            raise UpdaterError('the download stopped at %d of %d bytes; run the updater again' % (got, length))
        LOG.note('H9XASH.zip SHA-256 %s, %d bytes' % (h.hexdigest(), got))
        new = self.extract + '.new'
        rmtree(new)
        try:
            with zipfile.ZipFile(part) as zf:
                names = zf.infolist()
                prog = Progress('unpacking (each file\'s CRC is checked)')
                for k, zi in enumerate(names, 1):
                    parts = zi.filename.replace('\\', '/').split('/')
                    if zi.filename.startswith(('/', '\\')) or '..' in parts or ':' in zi.filename:
                        raise UpdaterError('H9XASH.zip holds an unsafe path: %r' % zi.filename)
                    zf.extract(zi, xp(new))
                    prog.update('%d of %d files' % (k, len(names)))
                prog.done('%d files' % len(names))
        except zipfile.BadZipFile as e:
            raise UpdaterError('H9XASH.zip is damaged (%s); run the updater again to download it again' % e)
        rmtree(self.extract)
        os.replace(xp(new), xp(self.extract))
        os.remove(part)
        meta = {'complete': True, 'url': self.url, 'etag': etag, 'last_modified': modified, 'length': got,
                'sha256': h.hexdigest(), 'downloaded': time.strftime('%Y-%m-%d %H:%M')}
        save_json(meta_path, meta)
        return self._done(meta, 'downloaded')

    def _done(self, meta, how):
        LOG.say('  H9XASH.zip: %s' % how)
        if not os.path.isdir(os.path.join(self.root, 'ts')):
            raise UpdaterError('H9XASH.zip has no H9XASH\\ts folder')
        self.info = {'kind': 'zip', 'url': self.url, 'last_modified': meta.get('last_modified') or '',
                     'sha256': meta.get('sha256') or '', 'length': meta.get('length') or 0}
        return self.root

    def repair_pointers(self, rels):
        raise UpdaterError('H9XASH.zip holds Git LFS pointer files in place of game files (%s ...)' % rels[0])

    def describe(self):
        return 'H9XASH.zip (%s)' % (self.info.get('last_modified') or 'no date')

    def stage_script(self):
        return None

    def seed_sources(self, rel):
        if rel.lower() in ('networking.ini', 'terms_seen.ini', 'ts\\tempdecal.wad'):
            return [os.path.join(self.root, native(rel))]
        return []


# ---- the release, from the site's files/ -------------------------------------------------------

def _safe_rel(path):
    """A manifest path as a relative Windows path, or None when it could leave the folder."""
    if not isinstance(path, str) or not path or len(path) > 400:
        return None
    parts = path.replace('\\', '/').split('/')
    if path.startswith(('/', '\\')) or ':' in path or any(p in ('', '.', '..') for p in parts):
        return None
    if any(ord(c) < 32 or c in '<>"|?*' for c in path):
        return None
    return '\\'.join(parts)


# The optional HD textures sit beside the client's files, as their own store with their own
# manifest: files/hd/manifest.json and files/hd/<sha256>. A separate manifest is what makes
# them optional -- a player who does not want 10.5 GB never reads it -- and a separate folder
# is what lets them be served from somewhere else entirely. They install into ts\materials,
# which the engine reads INSTEAD of the textures inside the maps and models, and falls back
# to those the moment the folder is gone (docs\HD_TEXTURES.txt).
HD_SUBDIR = 'hd/'
HD_CACHE = 'web-hd'
HD_INSTALL = os.path.join('ts', 'materials')
HD_STATE = 'hd'          # the pack's own installed.json, under the client's state folder


class WebSource(Source):
    """The release stage-h9xash.ps1 publishes on the site (tools\\updater\\publish_files.py):
    files/manifest.json, and each file under files/<its SHA-256>. Only the files an update needs
    are downloaded, each checked against its SHA-256; a download cut short resumes where it
    stopped."""
    kind = 'web'
    on_fetch = None  # told (bytes done, bytes in all, file, files, its path, its size) as a download goes on (run_prepare)
    on_have = None   # told how many of the files an earlier try has left in the cache already

    def __init__(self, cache, url, name='web'):
        # `name` keeps two of these apart in the cache: the client under web/, the optional
        # HD textures under web-hd/. Without it the second overwrites the first's manifest.
        self.dir = os.path.join(cache, name)
        self.blobs = os.path.join(self.dir, 'files')
        self.url = url if url.endswith('/') else url + '/'
        self.info = {}
        self.manifest = None

    def _open(self, name, headers=None):
        h = dict(WEB_HEADERS)
        h.update(headers or {})
        return h9tls.urlopen(urllib.request.Request(self.url + name, headers=h), 60)

    def sync(self):
        os.makedirs(self.dir, exist_ok=True)
        meta_path = os.path.join(self.dir, 'source.json')
        saved_path = os.path.join(self.dir, 'manifest.json')
        meta = load_json(meta_path) or {}
        saved = load_json(saved_path)
        headers = {'Accept-Encoding': 'gzip'}
        if saved is not None and meta.get('etag'):
            headers['If-None-Match'] = meta['etag']
        if saved is not None and meta.get('last_modified'):
            headers['If-Modified-Since'] = meta['last_modified']
        LOG.say('Checking %smanifest.json ...' % self.url)
        try:
            resp = self._open('manifest.json', headers)
        except urllib.error.HTTPError as e:
            if e.code == 304 and saved is not None:
                manifest, how = saved, 'unchanged since the last check'
            elif e.code == 404:
                raise UpdaterError('%smanifest.json is not there (404): H9XASH has not been published at that '
                                   'address' % self.url)
            else:
                raise UpdaterError('%s answered %d %s' % (self.url, e.code, e.reason))
        except (urllib.error.URLError, OSError) as e:
            raise UpdaterError('cannot reach %s: %s' % (self.url, getattr(e, 'reason', e)))
        else:
            with resp:
                body = resp.read(64 * 1048576 + 1)
                if len(body) > 64 * 1048576:
                    raise UpdaterError('%smanifest.json is larger than 64 MB' % self.url)
                if (resp.headers.get('Content-Encoding') or '').lower() == 'gzip':
                    body = gzip.decompress(body)
                meta = {'etag': resp.headers.get('ETag'), 'last_modified': resp.headers.get('Last-Modified')}
            try:
                manifest = json.loads(body.decode('utf-8'))
            except ValueError:
                raise UpdaterError('%smanifest.json is not a manifest (not JSON)' % self.url)
            how = 'downloaded'
        self.manifest = self._checked(manifest)
        self.known = manifest['known'] if isinstance(manifest.get('known'), dict) else {}
        if how == 'downloaded':
            save_json(saved_path, manifest)
            save_json(meta_path, meta)
        self.info = {'kind': 'web', 'url': self.url, 'build': manifest.get('build') or '',
                     'published': manifest.get('published') or ''}
        LOG.say('  manifest.json: %s' % how)
        return None

    def _checked(self, manifest):
        if not isinstance(manifest, dict) or manifest.get('format') != 1 or not isinstance(manifest.get('files'), list):
            raise UpdaterError('%smanifest.json is not a manifest this updater reads (format %r); a newer '
                               'H9XASH-Updater may be needed' % (self.url, getattr(manifest, 'get', lambda k: None)('format')))
        for key in ('files', 'seeds'):
            for e in manifest.get(key) or []:
                if not isinstance(e, dict) or _safe_rel(e.get('path')) is None or not HEX64.match(str(e.get('sha256'))) \
                        or not isinstance(e.get('size'), int) or e['size'] < 0:
                    raise UpdaterError('%smanifest.json holds an entry this updater refuses: %r' % (self.url, e))
        return manifest

    def release(self, rules):
        files = {}
        for e in self.manifest['files']:
            rel = _safe_rel(e['path'])
            if not rules.skip_reason(rel):
                files[rel.lower()] = [rel, e['size'], e['sha256']]
        return files

    def describe(self):
        i = self.info
        return '%s build %s%s' % (i.get('url', ''), i.get('build') or '?',
                                 ' (published %s)' % i['published'] if i.get('published') else '')

    def seeds(self):
        return [_safe_rel(e['path']) for e in self.manifest.get('seeds') or []]

    def seed_sources(self, rel):
        for e in self.manifest.get('seeds') or []:
            if _safe_rel(e['path']).lower() == rel.lower():
                self.fetch([(rel, e['size'], e['sha256'])], quiet=True)
                return [self.local_path(rel, e['sha256'])]
        return []

    def local_path(self, rel, sha):
        return os.path.join(self.blobs, sha)

    def _cached(self, sha, size):
        path = xp(self.local_path('', sha))
        return os.path.isfile(path) and os.path.getsize(path) == size

    def fetch(self, items, quiet=False):
        """Downloads the files of these (rel, size, sha256) items that the cache does not hold yet."""
        os.makedirs(self.blobs, exist_ok=True)
        need = {}
        for rel, size, sha in sorted(items, key=lambda x: x[0].lower()):
            need.setdefault(sha, (size, rel))
        if self.on_have:
            self.on_have(sum(1 for sha, (size, _rel) in need.items() if self._cached(sha, size)))
        todo = [(sha, size, rel) for sha, (size, rel) in need.items() if not self._cached(sha, size)]
        if not todo:
            return
        total = sum(size for _sha, size, _rel in todo)
        prog = Progress('downloading') if not quiet else None
        done = [0]
        for k, (sha, size, rel) in enumerate(todo, 1):
            def tick(n, k=k, rel=rel, size=size):
                done[0] += n
                if self.on_fetch:
                    self.on_fetch(done[0], total, k, len(todo), rel, size)
                if prog:
                    pct = (done[0] * 100 // total) if total else 100
                    prog.update('%s %3d%%  %d of %d files, %s of %s'
                                % (paint(bar(done[0], total), 'bar'), pct, k, len(todo),
                                   mb(done[0]), mb(total)))
            tick(0)
            self._download(sha, size, tick)
        if prog:
            prog.done('%d files, %s, every one matches its SHA-256' % (len(todo), mb(total)), 'ok')

    def _download(self, sha, size, tick):
        """One file into the cache as <sha>.part, resumed from what an earlier try left there,
        and renamed to <sha> only once its size and SHA-256 match."""
        final = os.path.join(self.blobs, sha)
        part = final + '.part'
        errors = mismatches = 0
        while True:
            have = os.path.getsize(part) if os.path.isfile(part) else 0
            if have > size:
                os.remove(part)
                have = 0
            h = hashlib.sha256()
            if have:
                with open(part, 'rb') as f:
                    while True:
                        b = f.read(1 << 20)
                        if not b:
                            break
                        h.update(b)
            try:
                if have < size:
                    with self._open(sha, {'Range': 'bytes=%d-' % have} if have else None) as resp:
                        if have and resp.status != 206:
                            have, h = 0, hashlib.sha256()
                        with open(part, 'ab' if have else 'wb') as f:
                            while True:
                                b = resp.read(1 << 20)
                                if not b:
                                    break
                                f.write(b)
                                h.update(b)
                                tick(len(b))
                elif not os.path.isfile(part):
                    open(part, 'wb').close()
            except urllib.error.HTTPError as e:
                if e.code == 404:
                    raise UpdaterError('the site has no file %s that its manifest names (404): it is being '
                                       'published right now, or the publish is incomplete. Try again later.' % sha)
                if e.code == 416 and have:
                    os.remove(part)
                    continue
                raise UpdaterError('%s%s answered %d %s' % (self.url, sha, e.code, e.reason))
            except (urllib.error.URLError, http.client.HTTPException, OSError) as e:
                errors += 1
                if errors >= 3:
                    raise UpdaterError('the download stopped (%s); run the updater again: it goes on from there'
                                       % getattr(e, 'reason', e))
                LOG.note('download of %s stopped (%s); going on from where it stopped' % (sha, e))
                time.sleep(2)
                continue
            got = os.path.getsize(part)
            if got == size and h.hexdigest() == sha:
                os.replace(part, final)
                return
            LOG.note('%s: %d bytes, SHA-256 %s, does not match; downloading it again' % (sha, got, h.hexdigest()))
            os.remove(part)
            mismatches += 1
            if mismatches >= 2:
                raise UpdaterError('the file %s from the site does not match its SHA-256 (downloaded twice)' % sha)

    def finish(self):
        # Everything downloaded is installed now: the cache keeps only the manifest.
        rmtree(self.blobs)


# Files a new install starts from, copied only when the install has none: the player edits them
# afterwards, so they are never owned, replaced or removed. (ts\config.cfg is not among
# them: the engine runs ts\config.stock.cfg while there is none.)
SEEDS = ['networking.ini', 'terms_seen.ini', 'ts\\tempdecal.wad']


# ---- a server's settings ------------------------------------------------------------------------
# A settings file somebody edited is theirs: an update leaves it as it is and removes none. The lists of what the server loads
# are the exception: a new mode is a new line in them. They are always the release's, and what the host had changed in one goes
# on: plugins he added and plugins he switched off into plugins-custom.ini beside it, which AMX Mod X reads after plugins.ini
# and no update ships; for Metamod and the modules, which read one list only, back into the new list. The file as it was stays
# in .h9xash-updater\your-configs. docs\SERVER_CUSTOM.txt.

CONFIG_FILES = re.compile(r'^(ts/addons/amxmodx/configs/.+\.(cfg|ini)|ts/(server|listenserver|game|autoexec|userconfig)\.cfg'
                          r'|ts/(mapcycle|motd)\.txt|(ts/addons/)?rcbot/[^/]+\.ini|ts/addons/(hookmod|entmod)/[^/]+\.(txt|cfg|ini)'
                          r'|h9xash_server(_debug)?\.(bat|sh))$')
LIST_FILES = {'ts/addons/amxmodx/configs/plugins.ini': 'plugins', 'ts/addons/amxmodx/configs/arp-legacy/plugins.ini': 'plugins',
              'ts/addons/amxmodx/configs/modules.ini': 'modules', 'ts/addons/metamod/plugins.ini': 'metamod'}
CUSTOM_LIST = 'plugins-custom.ini'
YOURS_DIR = 'your-configs'
_LIST_LINE = {'plugins': re.compile(r'([A-Za-z0-9][\w./\\-]*\.amxx)(?:\s+(\w+))?\s*$', re.I),
              'modules': re.compile(r'([A-Za-z0-9][\w.-]*)()\s*$'),
              'metamod': re.compile(r'((?:win32|linux|linux_i[3-6]86)\s+[\w./\\-]+\.(?:dll|so))\b()', re.I)}


def slashes(rel):
    return rel.replace('\\', '/').lower()


def config_kind(rel):
    """'plugins', 'modules' or 'metamod' for a list of what the server loads, 'own' for a settings file, else ''."""
    low = slashes(rel)
    return LIST_FILES.get(low) or ('own' if CONFIG_FILES.match(low) else '')


def text_hash(data):
    """A settings file's hash whatever its line ends and the spaces at the ends of its lines: the manifest's "known" holds those
    of every version H9 ever shipped, so one from an old ZIP is not taken for one the host edited."""
    lines = [line.rstrip() for line in data.replace(b'\r', b'').split(b'\n')]
    return hashlib.sha256(b'\n'.join(lines).rstrip()).hexdigest()[:16]


def parse_list(text, kind):
    """(on, off) of a list: {name: line} of what it loads, and {name} of what stands in it behind a ; or as "disabled"."""
    on, off = {}, set()
    for raw in text.split('\n'):
        line = raw.strip()
        commented = line.startswith(';')
        body = line.lstrip('; \t').split(';')[0].strip()
        m = _LIST_LINE[kind].match(body)
        if not m:
            continue
        name = ' '.join(slashes(m.group(1)).split())
        if commented or (m.group(2) or '').lower() == 'disabled':
            off.add(name)
        else:
            on.setdefault(name, body)
    return on, off - set(on)


def read_text(path):
    try:
        with open(xp(path), 'rb') as f:
            return f.read().decode('latin-1').replace('\r\n', '\n')
    except FileNotFoundError:
        return None


def write_text(path, text):
    os.makedirs(xp(os.path.dirname(path)), exist_ok=True)
    with open(xp(path + '.h9new'), 'wb') as f:
        f.write(text.replace('\n', '\r\n' if os.name == 'nt' else '\n').encode('latin-1'))
    os.replace(xp(path + '.h9new'), xp(path))


def carry_lists(plan, release, install, stage, state_dir, state, known):
    """Before the lists the host had changed are replaced: a copy of each, and his changes carried over."""
    keep_dir = os.path.join(state_dir, YOURS_DIR, time.strftime('%Y%m%d-%H%M%S'))
    for rel in plan.lists:
        kind = config_kind(rel)
        mine, staged = read_text(os.path.join(install, rel)), os.path.join(stage, rel)
        new = read_text(staged)
        copy = os.path.join(keep_dir, rel)
        os.makedirs(xp(os.path.dirname(copy)), exist_ok=True)
        shutil.copy2(xp(os.path.join(install, rel)), xp(copy))
        shipped = (known.get('lists') or {}).get(slashes(rel))
        on, off = parse_list(mine, kind)
        new_on, _new_off = parse_list(new, kind)

        def ours(name):
            # on in a list H9 shipped once, and no longer: dropped by H9, not added by the host
            if shipped:
                return name in shipped.get('on', ())
            key = 'ts\\addons\\amxmodx\\plugins\\' + name.replace('/', '\\')
            return kind == 'plugins' and (key in release or key in state.files)

        added = [line for name, line in on.items() if name not in new_on and not ours(name)]
        # off in the host's and on in the new one: the host's doing, unless H9 shipped it switched off once
        sure = shipped or rel.lower() in state.files
        stopped = [name for name in sorted(off) if sure and name in new_on and name not in (shipped or {}).get('off', ())]
        LOG.say('  %s: the new list is in; yours is kept in %s' % (rel, copy))
        if kind == 'plugins':
            custom = os.path.join(install, os.path.dirname(rel), CUSTOM_LIST)
            have = read_text(custom)
            named = set().union(*parse_list(have or '', kind))
            lines = [line for line in added if ' '.join(slashes(line.split()[0]).split()) not in named]
            lines += ['%s disabled' % new_on[name].split()[0] for name in stopped if name not in named]
            if lines:
                head = '; plugins-custom.ini -- this server\'s own plugins. No update touches this file (docs\\SERVER_CUSTOM.txt).\n'
                text = head if have is None else have + ('' if have.endswith('\n') or not have else '\n')
                text += '\n; taken over from your own plugins.ini by the update of %s\n' % time.strftime('%Y-%m-%d')
                write_text(custom, text + '\n'.join(lines) + '\n')
        else:
            lines = added + ['%s (off)' % name for name in stopped]
            if lines:
                out = []
                for line in new.rstrip('\n').split('\n'):
                    at = parse_list(line, kind)[0]
                    out.append(';' + line if at and next(iter(at)) in stopped else line)
                if added:
                    out += ['', '; this server\'s own, kept by the updater'] + added
                write_text(staged, '\n'.join(out) + '\n')
                plan.mine[rel.lower()] = [rel, -1, 0, release[rel.lower()][2]]
        for line in lines:
            LOG.say('    yours, kept: ' + line)


# ---- manifests ---------------------------------------------------------------------------------

def scan_release(root, rules, hash_cache):
    """{key: [rel, size, sha256]} of the release, and the files that are still LFS pointers."""
    files, pointers = {}, []
    total, count = 0, 0
    prog = Progress('checking the release')
    stack = ['']
    while stack:
        rel_dir = stack.pop()
        with os.scandir(xp(os.path.join(root, rel_dir) if rel_dir else root)) as it:
            entries = list(it)
        for e in entries:
            rel = e.name if not rel_dir else rel_dir + '\\' + e.name
            if e.is_symlink() or getattr(e, 'is_junction', lambda: False)():
                continue
            if e.is_dir(follow_symlinks=False):
                if rules.skip_reason(rel, True) is None:
                    stack.append(rel)
                continue
            if not e.is_file(follow_symlinks=False) or rules.skip_reason(rel):
                continue
            st = e.stat(follow_symlinks=False)
            key = rel.lower()
            cached = hash_cache.get(key)
            if cached and cached[0] == st.st_size and cached[1] == st.st_mtime_ns:
                sha = cached[2]
            else:
                if st.st_size < 1024:
                    with open(xp(os.path.join(root, rel)), 'rb') as f:
                        if f.read(len(LFS_POINTER)) == LFS_POINTER:
                            pointers.append(rel)
                sha = sha256_file(os.path.join(root, rel))
                hash_cache[key] = [st.st_size, st.st_mtime_ns, sha]
            files[key] = [rel, st.st_size, sha]
            total += st.st_size
            count += 1
            prog.update('%d files, %s' % (count, mb(total)))
    prog.done('%d files, %s' % (count, mb(total)))
    for k in [k for k in hash_cache if k not in files]:
        del hash_cache[k]
    return files, pointers


class State:
    """What the updater installed in one folder: the files it owns, with size, time and hash."""

    def __init__(self, state_dir):
        self.path = os.path.join(state_dir, 'installed.json')
        data = load_json(self.path) or {}
        self.source = data.get('source') or {}
        self.installed = data.get('installed') or ''
        self.files = {}
        for rel, size, mtime, sha in data.get('files') or []:
            self.files[rel.lower()] = [rel, size, mtime, sha]
        self.exists = bool(data)

    def save(self, source, files):
        data = {'format': 1, 'updater': VERSION, 'installed': time.strftime('%Y-%m-%d %H:%M:%S'),
                'source': source, 'files': sorted(files.values())}
        save_json(self.path, data)


class Plan:
    def __init__(self):
        self.add, self.replace, self.remove = [], [], []
        self.kept_changed, self.overwritten_changed = [], []
        self.same = 0
        self.lists = []  # those of replace that are lists the host had changed (carry_lists)
        self.mine = {}   # settings files that are not the release's: what installed.json says of them, {key: [rel, -1, 0, sha256]}

    def empty(self):
        return not (self.add or self.replace or self.remove)

    def copy_bytes(self):
        return sum(x[1] for x in self.add + self.replace)


def current_sha(path, size, owned):
    """The hash of an installed file, from what installed.json recorded when size and time still match."""
    st = os.stat(xp(path))
    if stat.S_ISDIR(st.st_mode):
        raise UpdaterError('%s is a folder, but the release has a file there' % path)
    if owned and owned[1] == st.st_size and owned[2] == st.st_mtime_ns:
        return owned[3]
    if size is not None and st.st_size != size:
        return None
    return sha256_file(path)


def host_edited(path, rel, owned, known):
    """Whether somebody changed this settings file: it is neither what the updater put there nor any version H9 shipped."""
    if owned and sha256_file(path) == owned[3]:
        return False
    with open(xp(path), 'rb') as f:
        return text_hash(f.read()) not in ((known.get('configs') or {}).get(slashes(rel)) or ())


def make_plan(release, install, state, rules, full=False, known=None, tell=None):
    """What differs between the folder and the release. full (--repair): every file is read, also one whose size and
    time still match what installed.json recorded, so one damaged without a new time is found. A settings file the host
    edited stays his; known: the versions H9 shipped (the manifest's). tell(n, files): how far it is."""
    plan = Plan()
    prog = Progress('comparing with your install')
    n = 0
    for key, (rel, size, sha) in sorted(release.items()):
        n += 1
        prog.update('%d of %d files' % (n, len(release)))
        if tell:
            tell(n, len(release))
        target = os.path.join(install, rel)
        owned = state.files.get(key)
        if not os.path.lexists(xp(target)):
            plan.add.append((rel, size, sha))
            continue
        cur = current_sha(target, size, None if full else owned)
        if cur == sha:
            plan.same += 1
            continue
        kind = config_kind(rel)
        if kind and host_edited(target, rel, owned, known or {}):
            if kind == 'own' or (owned and owned[3] == sha and not full):
                # the version it was made from stays on record, so it counts as edited at the next update too
                plan.mine[key] = [rel, -1, 0, owned[3] if owned else '']
                continue
            plan.lists.append(rel)
            plan.replace.append((rel, size, sha))
            continue
        plan.replace.append((rel, size, sha))
        if owned and cur != owned[3]:
            plan.overwritten_changed.append(rel)
    for key, owned in sorted(state.files.items()):
        if key in release or rules.skip_reason(owned[0]) or config_kind(owned[0]):
            continue
        target = os.path.join(install, owned[0])
        if not os.path.isfile(xp(target)):
            continue
        if current_sha(target, None, None if full else owned) == owned[3]:
            plan.remove.append((owned[0], owned[1], owned[3]))
        else:
            plan.kept_changed.append(owned[0])
    prog.done('%d files compared' % n)
    return plan


# ---- applying an update, and undoing it --------------------------------------------------------

def _journal_paths(state_dir):
    rb = os.path.join(state_dir, 'rollback')
    return rb, os.path.join(rb, 'journal.jsonl'), os.path.join(rb, 'files'), os.path.join(rb, 'installed.prev.json')


def read_journal(state_dir):
    """(header, ops, done) of the last update's journal, or None when there is none."""
    _, journal, _, _ = _journal_paths(state_dir)
    try:
        with open(xp(journal), 'r', encoding='utf-8') as f:
            lines = f.read().split('\n')
    except OSError:
        return None
    header, ops, done = None, [], False
    for line in lines:
        try:
            rec = json.loads(line)
        except ValueError:
            continue
        if header is None:
            header = rec
        elif rec.get('done'):
            done = True
        elif rec.get('op'):
            ops.append(rec)
    return (header, ops, done) if header else None


def _clear_readonly(path):
    try:
        os.chmod(xp(path), stat.S_IWRITE | stat.S_IREAD)
    except OSError:
        pass


def _replace(src, dst):
    try:
        os.replace(xp(src), xp(dst))
    except PermissionError:
        _clear_readonly(dst)
        try:
            os.replace(xp(src), xp(dst))
        except PermissionError:
            # this program's own file, which it is running from: renamed aside, and the new one put in its place
            if own_exe() != os.path.normcase(os.path.abspath(dst)):
                raise
            aside = dst + ASIDE
            try:
                os.remove(xp(aside))
            except OSError:
                pass
            os.replace(xp(dst), xp(aside))
            os.replace(xp(src), xp(dst))


def _prune_empty_dirs(install, rel):
    d = os.path.dirname(os.path.join(install, rel))
    top = os.path.normcase(os.path.abspath(install))
    while os.path.normcase(os.path.abspath(d)) != top and len(d) > len(top):
        try:
            os.rmdir(xp(d))
        except OSError:
            return
        d = os.path.dirname(d)


def stage_files(plan, source, stage):
    """Copies every new and changed file under stage, and checks each copy's SHA-256."""
    items = plan.add + plan.replace
    total = plan.copy_bytes()
    done_bytes = 0
    prog = Progress('copying and checking')
    for k, (rel, size, sha) in enumerate(items, 1):
        src = source.local_path(rel, sha)
        dst = os.path.join(stage, rel)
        os.makedirs(xp(os.path.dirname(dst)), exist_ok=True)
        with open(xp(src), 'rb') as fi, open(xp(dst), 'wb') as fo:
            shutil.copyfileobj(fi, fo, 1 << 20)
        got = sha256_file(dst)
        if got != sha or os.path.getsize(xp(dst)) != size:
            raise UpdaterError('%s does not match the release (SHA-256 %s, expected %s): the download '
                               'cache changed or the disk is failing. Nothing was installed.' % (rel, got[:16], sha[:16]))
        if size < 1024:
            with open(xp(dst), 'rb') as f:
                if f.read(len(LFS_POINTER)) == LFS_POINTER:
                    raise UpdaterError('%s in the release is a Git LFS pointer, not the game file. Nothing was '
                                       'installed.' % rel)
        done_bytes += size
        prog.update('%d of %d files, %s of %s' % (k, len(items), mb(done_bytes), mb(total)))
    prog.done('%d files, %s, all match the release' % (len(items), mb(total)), 'ok')


def apply_plan(plan, source, install, state_dir, state, release, source_info, known=None):
    stage = os.path.join(state_dir, 'stage')
    rmtree(stage)
    stage_files(plan, source, stage)
    refuse_if_running(install)
    carry_lists(plan, release, install, stage, state_dir, state, known or {})

    rb, journal, backups, prev = _journal_paths(state_dir)
    rmtree(rb)
    os.makedirs(xp(backups))
    save_json(prev, {'source': state.source, 'installed': state.installed,
                     'files': sorted(state.files.values())} if state.exists else {'none': True})
    jf = open(xp(journal), 'w', encoding='utf-8', newline='\n')

    def record(rec):
        jf.write(json.dumps(rec) + '\n')
        jf.flush()

    record({'started': time.strftime('%Y-%m-%d %H:%M:%S'), 'from': state.source, 'to': source_info,
            'add': len(plan.add), 'replace': len(plan.replace), 'remove': len(plan.remove)})
    os.fsync(jf.fileno())
    prog = Progress('installing')
    steps = len(plan.replace) + len(plan.add) + len(plan.remove)
    n = 0
    try:
        for rel, _size, _sha in plan.replace:
            target, backup = os.path.join(install, rel), os.path.join(backups, rel)
            record({'op': 'replace', 'rel': rel})
            os.makedirs(xp(os.path.dirname(backup)), exist_ok=True)
            try:
                os.link(xp(target), xp(backup))
            except OSError:
                shutil.copy2(xp(target), xp(backup + '.part'))
                os.replace(xp(backup + '.part'), xp(backup))
            _replace(os.path.join(stage, rel), target)
            n += 1
            prog.update('%d of %d' % (n, steps))
        for rel, _size, _sha in plan.add:
            target = os.path.join(install, rel)
            record({'op': 'add', 'rel': rel})
            os.makedirs(xp(os.path.dirname(target)), exist_ok=True)
            os.replace(xp(os.path.join(stage, rel)), xp(target))
            n += 1
            prog.update('%d of %d' % (n, steps))
        for rel, _size, _sha in plan.remove:
            target, backup = os.path.join(install, rel), os.path.join(backups, rel)
            record({'op': 'remove', 'rel': rel})
            os.makedirs(xp(os.path.dirname(backup)), exist_ok=True)
            _replace(target, backup)
            _prune_empty_dirs(install, rel)
            n += 1
            prog.update('%d of %d' % (n, steps))
        prog.done('%d changes made' % steps)
        state.save(source_info, installed_files(release, install, plan.mine))
        record({'done': True, 'finished': time.strftime('%Y-%m-%d %H:%M:%S')})
        os.fsync(jf.fileno())
        jf.close()
    except BaseException as e:
        prog.done()
        jf.close()
        LOG.say('The update stopped part way (%s). Putting every file back as it was...'
                % (e if isinstance(e, Exception) else 'interrupted'))
        undo(install, state_dir)
        if isinstance(e, OSError):
            raise UpdaterError('a game file could not be replaced (%s: %s), so every file was put back as it '
                               'was. A program may have it open: close it and run the updater again.'
                               % (getattr(e, 'filename', '') or '?', e.strerror or e)) from e
        raise
    finally:
        rmtree(stage)


def installed_files(release, install, mine=()):
    """installed.json's file list: each release file as it now is in the install, and the host's own settings files as plan.mine says."""
    files = {}
    for key, (rel, _size, sha) in release.items():
        if key in mine:
            files[key] = mine[key]
            continue
        st = os.stat(xp(os.path.join(install, rel)))
        files[key] = [rel, st.st_size, st.st_mtime_ns, sha]
    return files


def undo(install, state_dir):
    """Puts back what the last update changed, from its journal. Safe to run again after a crash."""
    j = read_journal(state_dir)
    if not j:
        return False
    header, ops, _done = j
    rb, _journal, backups, prev = _journal_paths(state_dir)
    restored = removed = 0
    for rec in reversed(ops):
        rel = rec['rel']
        target, backup = os.path.join(install, rel), os.path.join(backups, rel)
        if rec['op'] in ('replace', 'remove'):
            if os.path.lexists(xp(backup)):
                os.makedirs(xp(os.path.dirname(target)), exist_ok=True)
                _replace(backup, target)
                restored += 1
        elif rec['op'] == 'add':
            if os.path.lexists(xp(target)):
                _clear_readonly(target)
                os.remove(xp(target))
                _prune_empty_dirs(install, rel)
                removed += 1
    old = load_json(prev)
    state_path = os.path.join(state_dir, 'installed.json')
    if old is None:
        raise UpdaterError('the rollback has no copy of the previous installed.json; nothing more was changed')
    if old.get('none'):
        if os.path.exists(state_path):
            os.remove(state_path)
    else:
        old.update({'format': 1, 'updater': VERSION})
        save_json(state_path, old)
    rmtree(rb)
    LOG.say('  %d files put back, %d files the update had added removed.' % (restored, removed))
    return True


# ---- the steps a run goes through --------------------------------------------------------------

def git_checkout_root(path):
    d = os.path.abspath(path)
    while True:
        if os.path.exists(os.path.join(d, '.git')):
            return d
        parent = os.path.dirname(d)
        if parent == d:
            return None
        d = parent


def install_dir_problem(path, cache, force):
    path = os.path.abspath(path)
    if os.path.dirname(path) == path:
        return 'a drive root is not a game folder; use a folder such as %s' % os.path.join(path, 'H9XASH')
    if os.path.isfile(path):
        return '%s is a file' % path
    # A source tree is the wrong thing to point an updater at: it would overwrite work with a
    # release. But some people keep the copy they actually PLAY inside one, and the updater
    # refusing outright left them with no way to use it at all. --force is them saying they know
    # which folder this is; it stays a refusal without it, because the accident it prevents is
    # expensive and silent.
    repo = git_checkout_root(path)
    if repo and not force:
        return ('%s is inside a git checkout (%s). The updater keeps a player\'s copy up to date, not a '
                'source tree: choose a folder outside it, or pass --force if this really is a copy you '
                'play rather than one you work on.' % (path, repo))
    parent = os.path.dirname(path)
    if (os.path.isdir(os.path.join(parent, 'xash3d-h9-patches')) or os.path.isfile(os.path.join(parent, 'export.bat'))) \
            and not force:
        return ('%s sits in a TS Match Mode source folder (%s): choose a folder outside it, or pass '
                '--force if this really is a copy you play.' % (path, parent))
    c, p = os.path.normcase(os.path.abspath(cache)), os.path.normcase(path)
    if c == p or c.startswith(p + os.sep) or p.startswith(c + os.sep):
        return 'the install folder and the download cache (%s) must not be inside each other' % cache
    if os.path.isdir(path) and not force and not looks_like_h9xash(path) \
            and not os.path.isdir(os.path.join(path, STATE_DIR)) and os.listdir(path):
        return ('%s already holds other files and no H9XASH. Choose an empty folder or an H9XASH folder '
                '(or pass --force).' % path)
    return None


def ask(prompt, default=''):
    try:
        answer = input(prompt)
    except EOFError:
        return default
    return answer.strip().strip('"').strip() or default


def ask_yes(prompt, default=True):
    answer = ask(prompt + (' [Y/n] ' if default else ' [y/N] '), '').lower()
    return default if not answer else answer.startswith('y')


# ---- the install's own preferences (updater.ini) ------------------------------------------------
# A player's answers that should outlive one run and are nobody else's business: whether to offer
# the HD textures again, for one. The file sits in the H9XASH folder beside the game. It is the
# PLAYER'S file, so it is never published and never updated: the stage leaves it out the way it
# leaves out config.cfg, and updater.ini.example ships instead, so a fresh install has something to
# read and nobody's answers are overwritten by an update. A missing, unreadable or malformed file
# simply means "no preferences", never an error: this is a convenience, and it must not be able to
# stop an update.
PREFS_NAME = 'updater.ini'


def prefs_path(install):
    return os.path.join(install, PREFS_NAME)


def prefs_get(install, section, key, default=None):
    cp = configparser.ConfigParser()
    try:
        if not cp.read(prefs_path(install), encoding='utf-8'):
            return default
        return cp.get(section, key)
    except (configparser.Error, OSError, UnicodeDecodeError, ValueError):
        return default


def prefs_set(install, section, key, value):
    """Write one preference, keeping whatever else the file holds. Never fatal."""
    cp = configparser.ConfigParser()
    try:
        cp.read(prefs_path(install), encoding='utf-8')
    except (configparser.Error, OSError, UnicodeDecodeError, ValueError):
        cp = configparser.ConfigParser()   # unreadable: start it again rather than refuse
    try:
        if not cp.has_section(section):
            cp.add_section(section)
        cp.set(section, key, str(value))
        with open(prefs_path(install), 'w', encoding='utf-8') as fh:
            fh.write('# H9XASH-Updater preferences, written by the updater and yours to edit.\n')
            fh.write('# It is never published and an update never replaces it.\n')
            cp.write(fh)
        return True
    except (configparser.Error, OSError, UnicodeDecodeError, ValueError):
        return False


def prefs_off(install, section, key):
    """True when the preference says no: 0, no, off or false."""
    v = prefs_get(install, section, key)
    return v is not None and str(v).strip().lower() in ('0', 'no', 'off', 'false')


def warn_source_folder(path):
    """Say it out loud when --force has pointed the updater at a source tree."""
    repo = git_checkout_root(path)
    parent = os.path.dirname(path)
    source = os.path.isdir(os.path.join(parent, 'xash3d-h9-patches')) or os.path.isfile(os.path.join(parent, 'export.bat'))
    if repo or source:
        LOG.say('NOTE: %s is inside %s. --force was given, so this is treated as a copy you play. '
                'An update writes release files over whatever is there; --rollback undoes the last one.'
                % (path, repo or parent))


def choose_install_dir(args, interactive):
    if args.dir:
        path = os.path.abspath(os.path.expandvars(args.dir))
        cache = args.cache or path + '-updater-cache'
        problem = install_dir_problem(path, cache, args.force)
        if problem:
            raise UpdaterError(problem)
        if args.force:
            warn_source_folder(path)
        return path, os.path.abspath(cache)
    here = exe_dir()
    default = here if looks_like_h9xash(here) else os.path.join(here, 'H9XASH')
    while True:
        if interactive:
            print('H9XASH folder: %s' % default)
            path = os.path.abspath(os.path.expandvars(ask('  Press Enter to use it, or type another folder: ', default)))
        else:
            path = default
        cache = os.path.abspath(args.cache or path + '-updater-cache')
        problem = install_dir_problem(path, cache, args.force)
        if not problem:
            return path, cache
        if not interactive:
            raise UpdaterError(problem + ' (give the folder with --dir)')
        print('  ' + problem)
        print()


def account_step(args, install, state_dir, interactive):
    if args.skip_link or args.check or not h9link.supported():
        return
    status, detail = h9link.status(install)
    LOG.note('account: %s %s' % (status, detail))
    if status == 'linked' and not args.link:
        LOG.say('Account: %s, for this Windows user on this PC.' % detail)
        return
    asked = os.path.join(state_dir, 'link-asked')
    first_run = not os.path.exists(os.path.join(state_dir, 'installed.json')) and not os.path.exists(asked)
    if not args.link and not (first_run and interactive):
        LOG.say('Account: %s. Run %s --link any time to link it.' % (detail, exe_name()))
        return
    print()
    print('Your havoc9.org account')
    print('  Linking tells H9 servers that this install is you, in place of a pasted player id.')
    print('  The link is stored protected for this Windows user: copied to another user or PC, it')
    print('  does not work there. You can skip this and link later from the game menu.')
    if status == 'linked':
        print('  This install is already linked; linking again replaces the account it is linked to.')
    if interactive and not ask_yes('Link this install to your havoc9.org account now?', default=True):
        LOG.say('Account: skipped.')
    else:
        h9link.link(install, say=LOG.say, interactive=interactive, site=args.link_site)
    try:
        with open(asked, 'w') as f:
            f.write(time.strftime('%Y-%m-%d %H:%M:%S\n'))
    except OSError:
        pass


def choose_source(args, cache):
    if args.source == 'web':
        return WebSource(cache, args.web_url)
    if args.source == 'zip':
        return ZipSource(cache, args.zip_url)
    git, missing = git_tools()
    if missing:
        raise UpdaterError('\n'.join([
            missing + '.',
            '--source git gets H9XASH from its git repository with Git and Git LFS. Install Git for',
            'Windows (it includes Git LFS): %s, or Git LFS on its own: %s,' % (GIT_FOR_WINDOWS, GIT_LFS_SITE),
            'then run the updater again. Without --source, the updater uses havoc9.org and needs neither.']))
    return GitSource(git, cache, args.repo, args.branch)


def read_release(source, cache):
    """The release as {key: [rel, size, sha256]}: the manifest's list for web, a hashed scan of the
    release folder for git and zip."""
    rules = Rules()
    script = source.stage_script()
    if script and os.path.isfile(script):
        with open(script, 'r', encoding='latin-1') as f:
            rules.add_from_stage_script(f.read())
        if rules.added:
            LOG.note('stage-h9xash.ps1 adds %d rules' % rules.added)
    if source.kind == 'web':
        return source.release(rules), rules
    cache_hashes_path = os.path.join(cache, 'release-hashes-%s.json' % source.kind)
    hash_cache = load_json(cache_hashes_path) or {}
    release, pointers = scan_release(source.root, rules, hash_cache)
    if pointers:
        LOG.say('%d files came down as Git LFS pointers; fetching them again...' % len(pointers))
        source.repair_pointers(pointers)
        release, pointers = scan_release(source.root, rules, hash_cache)
        if pointers:
            for p in pointers[:10]:
                LOG.note('  still a pointer: ' + p)
            raise UpdaterError('%d game files are still Git LFS pointers (%s ...): Git LFS could not download '
                               'them. Run the updater again later.' % (len(pointers), pointers[0]))
    save_json(cache_hashes_path, hash_cache)
    source.cleanup()
    return release, rules


def run_update(args, install, cache, state_dir, interactive):
    running = processes_in(install)
    if running and not args.check:
        LOG.say('%s is running from this folder: close it before the update is applied.'
                % ' and '.join(sorted(set(os.path.basename(p) for _, p in running))))
    source = choose_source(args, cache)
    os.makedirs(cache, exist_ok=True)
    source.sync()
    release, rules = read_release(source, cache)
    LOG.say('Release: %s, %d files' % (source.describe(), len(release)))

    state = State(state_dir)
    plan = make_plan(release, install, state, rules, args.repair, source.known)
    fresh = not state.exists and plan.same == 0 and not plan.replace
    LOG.say()
    LOG.say('  new files      %5d  (%s)' % (len(plan.add), mb(sum(x[1] for x in plan.add))))
    LOG.say('  changed files  %5d  (%s)' % (len(plan.replace), mb(sum(x[1] for x in plan.replace))))
    LOG.say('  removed files  %5d' % len(plan.remove))
    LOG.say('  unchanged      %5d' % plan.same)
    for word, items in (('new', plan.add), ('changed', plan.replace), ('removed', plan.remove)):
        for rel, _size, _sha in items:
            LOG.note('  %s %s' % (word, rel))
    if plan.mine:
        LOG.say('  your settings  %5d  (edited here, so they stay as they are)' % len(plan.mine))
        for rel, _size, _time, _sha in plan.mine.values():
            LOG.note('  edited here, kept: ' + rel)
    for rel in plan.lists:
        LOG.say('  %s was edited here: it is updated, and what you added or switched off is carried over' % rel)
    if plan.overwritten_changed:
        LOG.say('  %d of the changed files were edited in this folder since the last update; the update '
                'replaces them (the old copies stay in the rollback).' % len(plan.overwritten_changed), 'warn')
        for rel in plan.overwritten_changed:
            LOG.note('  edited here, replaced: ' + rel)
    if plan.kept_changed:
        LOG.say('  %d files the release no longer has were edited here, so they stay.' % len(plan.kept_changed))
        for rel in plan.kept_changed:
            LOG.note('  edited here, kept: ' + rel)

    if plan.empty():
        LOG.say()
        LOG.say('H9XASH is up to date.', 'ok')
        if args.check:
            return 0
        if not state.exists or state.source != source.info:
            state.save(source.info, installed_files(release, install, plan.mine))
        seed_and_dirs(source, install)
        source.finish()
        return 0
    if args.check:
        LOG.say()
        LOG.say('Check only (--check): nothing was changed.')
        return 0
    free = shutil.disk_usage(install).free
    # the stage, and for web the downloads too when the cache is on the same drive
    need = plan.copy_bytes() * (2 if source.kind == 'web' else 1) + 64 * 1048576
    if free < need:
        raise UpdaterError('not enough free space on the drive of %s: %s needed, %s free' % (install, mb(need), mb(free)))
    refuse_if_running(install)
    if interactive:
        print()
        if not ask_yes('Install H9XASH into %s?' % install if fresh else 'Apply this update?', default=True):
            LOG.say('Stopped: nothing was changed.')
            return 1
    LOG.say()
    source.fetch(plan.add + plan.replace)
    apply_plan(plan, source, install, state_dir, state, release, source.info, source.known)
    seed_and_dirs(source, install)
    source.finish()
    LOG.say()
    LOG.say('Done: H9XASH in %s is %s.' % (install, source.describe()), 'ok')
    if not fresh:
        LOG.say('If something is wrong, %s --rollback puts the previous files back.' % exe_name())
    LOG.say('Start the game with h9xash.bat in that folder.')
    return 0


def seed_and_dirs(source, install):
    rules = Rules()
    for rel in source.seeds():
        # a starter file is always one of a player's: anything else is no seed
        if not rel or not rules.skip_reason(rel):
            continue
        target = os.path.join(install, rel)
        if os.path.lexists(xp(target)):
            continue
        for src in source.seed_sources(rel):
            if os.path.isfile(xp(src)):
                os.makedirs(xp(os.path.dirname(target)), exist_ok=True)
                shutil.copyfile(xp(src), xp(target + '.h9new'))
                os.replace(xp(target + '.h9new'), xp(target))
                LOG.say('  %s: none here yet, the stock one was put in' % rel)
                break
    for rel in RECREATE_DIRS:
        os.makedirs(xp(os.path.join(install, rel)), exist_ok=True)


def run_rollback(install, state_dir, interactive):
    j = read_journal(state_dir)
    if not j or not j[2]:
        LOG.say('There is no finished update to roll back in %s.' % install)
        return 1
    header = j[0]
    to, frm = header.get('to') or {}, header.get('from') or {}
    LOG.say('The last update, %s: %s -> %s' % (header.get('started', '?'), describe_info(frm), describe_info(to)))
    LOG.say('  %s new, %s changed, %s removed files.' % (header.get('add'), header.get('replace'), header.get('remove')))
    refuse_if_running(install)
    if interactive and not ask_yes('Roll it back?', default=True):
        LOG.say('Stopped: nothing was changed.')
        return 1
    undo(install, state_dir)
    LOG.say('Rolled back. The next update installs the newer files again.')
    return 0


def describe_info(info):
    if info.get('kind') == 'git':
        return 'git %s (%s)' % (info.get('commit', '')[:10], info.get('date', ''))
    if info.get('kind') == 'zip':
        return 'H9XASH.zip (%s)' % info.get('last_modified', '')
    if info.get('kind') == 'web':
        return 'build %s from %s (published %s)' % (info.get('build') or '?', info.get('url', ''), info.get('published', ''))
    return 'files from before the updater'


def show_status(install, cache, state_dir):
    state = State(state_dir)
    LOG.say('H9XASH folder:   %s' % install)
    LOG.say('download cache:  %s' % cache)
    if state.exists:
        LOG.say('installed:       %s on %s, %d files' % (describe_info(state.source), state.installed, len(state.files)))
    else:
        LOG.say('installed:       nothing yet by the updater')
    hd = State(os.path.join(state_dir, HD_STATE))
    if hd.exists:
        LOG.say('HD textures:     %d files, %s on %s'
                % (len(hd.files), describe_info(hd.source), hd.installed))
    else:
        LOG.say('HD textures:     not installed (%s --hd)' % exe_name())
    j = read_journal(state_dir)
    LOG.say('rollback:        %s' % ('the update of %s can be rolled back' % j[0].get('started') if j and j[2] else 'none'))
    if h9link.supported():
        LOG.say('account:         %s' % h9link.status(install)[1])
    return 0


def hd_installed(state_dir):
    """True when this folder's HD textures were put there by the updater."""
    return os.path.isfile(os.path.join(state_dir, HD_STATE, 'installed.json'))


def hd_url_for(args):
    base = args.web_url if args.web_url.endswith('/') else args.web_url + '/'
    return args.hd_url or (base + HD_SUBDIR)


def hd_source(args, cache):
    return WebSource(cache, hd_url_for(args), name=HD_CACHE)


def hd_rules():
    """The player-file rules, and deliberately not the ones read from stage-h9xash.ps1.

    That script skips ts/materials on purpose, so that the ordinary release never carries ten
    gigabytes of textures. Reading its rules here would skip the entire HD pack instead.
    """
    return Rules()


def hd_wanted(args, install, state_dir, interactive):
    """Whether to do the HD pass at all, asking once if there is nobody to ask later."""
    if args.no_hd:
        return False
    if args.hd or hd_installed(state_dir):
        return True        # already installed means keep it up to date, like any other file
    if not interactive or args.check:
        LOG.say('HD textures: not installed. %s --hd downloads them.' % exe_name())
        return False
    # the player said "do not ask me again" on an earlier run: --hd still installs them
    if prefs_off(install, 'hd', 'offer'):
        LOG.note('HD textures: not offered (hd.offer is off in %s).' % PREFS_NAME)
        return False
    print()
    print(paint('Optional HD textures', 'head'))
    print('  Every texture in the game, AI-upscaled, installed into ts\\materials. The engine')
    print('  reads those in place of the textures inside the maps and the models, and goes')
    print('  straight back to the originals if they are removed.')
    print('  It is a large download and it needs a linked havoc9.org account.')
    print('  Saying no costs nothing: the game plays exactly as it does now, and')
    print('  %s --hd adds them whenever you want.' % exe_name())
    if not ask_yes('Download the HD textures now?', default=False):
        # a no is for this run; offer to make it permanent rather than asking at every update
        if not ask_yes('Offer them again next time?', default=True):
            if prefs_set(install, 'hd', 'offer', '0'):
                LOG.say('HD textures: skipped, and not offered again. '
                        '%s --hd still installs them, or set hd.offer = 1 in %s.'
                        % (exe_name(), PREFS_NAME))
            else:
                LOG.say('HD textures: skipped. (%s could not be written, so this will be asked '
                        'again next time.)' % PREFS_NAME)
            return False
        LOG.say('HD textures: skipped.')
        return False
    return True


def hd_account_ok(args, install, interactive):
    """The pack is for linked accounts, so link first if this install is not.

    This is the same device-code link the updater already offers: it opens havoc9.org in a
    browser and waits for the code shown there. Nothing about the pack is secret; the link is
    what ties a download to an account.
    """
    if not h9link.supported():
        return True        # no linking on this platform; the pack is not held back for it
    state, detail = h9link.status(install)
    if state == 'linked':
        LOG.say('  account: %s' % detail)
        return True
    # Started from the game's menu (--launch) somebody is at the screen even with --yes: the link needs no typing (the
    # browser opens, the code is shown, the updater waits), so it is offered there; not linked, the textures are skipped
    # and the game starts again with no error. Anything else without a person to ask stops as before.
    if not interactive and not getattr(args, 'launch', False):
        raise UpdaterError('the HD textures need a linked havoc9.org account: run '
                           '%s --link first, then --hd' % exe_name())
    print()
    print(paint('The HD textures are for linked accounts, and this install is %s.' % detail, 'warn'))
    h9link.link(install, say=LOG.say, interactive=True, site=args.link_site)
    state, detail = h9link.status(install)
    if state != 'linked':
        LOG.say('HD textures: skipped, the account was not linked.', 'warn')
        return False
    return True


def hd_step(args, install, cache, state_dir, interactive):
    """The optional HD textures, as their own delta update into the same folder."""
    if not hd_wanted(args, install, state_dir, interactive):
        return 0
    if not hd_account_ok(args, install, interactive):
        return 0

    hd_dir = os.path.join(state_dir, HD_STATE)
    os.makedirs(hd_dir, exist_ok=True)
    source = hd_source(args, cache)
    LOG.say()
    LOG.say('HD textures', 'head')
    source.sync()
    rules = hd_rules()
    release = source.release(rules)
    if not release:
        raise UpdaterError('%s lists no files' % hd_url_for(args))
    state = State(hd_dir)
    plan = make_plan(release, install, state, rules, args.repair)
    LOG.say('  new %d, changed %d, removed %d, unchanged %d'
            % (len(plan.add), len(plan.replace), len(plan.remove), plan.same))
    for word, items in (('new', plan.add), ('changed', plan.replace), ('removed', plan.remove)):
        for rel, _size, _sha in items:
            LOG.note('  %s %s' % (word, rel))
    if plan.empty():
        if not state.exists or state.source != source.info:
            state.save(source.info, installed_files(release, install))
        LOG.say('  up to date (%d textures).' % len(release), 'ok')
        return 0
    LOG.say('  to download: %s' % mb(plan.copy_bytes()))
    if args.check:
        LOG.say('  Check only (--check): nothing was changed.')
        return 0

    # the download cache, then the staged copies, then the files themselves. The same three
    # the client update needs, but on a pack this size it is worth saying so before starting.
    free = shutil.disk_usage(install).free
    need = plan.copy_bytes() * 2 + 64 * 1048576
    if free < need:
        raise UpdaterError('not enough free space on the drive of %s for the HD textures: %s '
                           'needed while they install, %s free' % (install, mb(need), mb(free)))
    refuse_if_running(install)
    source.fetch(plan.add + plan.replace)
    apply_plan(plan, source, install, hd_dir, state, release, source.info)
    LOG.say()
    LOG.say('  HD textures: %d in %s.' % (len(release), os.path.join(install, HD_INSTALL)), 'ok')
    LOG.say('  Turn them on in the game with %s, then restart it.' % paint('host_allow_materials 1', 'code'))
    LOG.say('  host_allow_materials 0 goes back to the textures inside the maps and models.')
    return 0


def hd_remove(args, install, cache, state_dir, interactive):
    """Take the HD textures back out, leaving nothing of them behind.

    Done as an update to an empty release rather than a delete, so it goes through the same
    journal: every file the updater put there is removed, anything else in the folder is left
    alone, and a removal interrupted half way is finished or undone on the next run.
    """
    hd_dir = os.path.join(state_dir, HD_STATE)
    state = State(hd_dir)
    if not state.exists:
        LOG.say('The HD textures are not installed in %s.' % install)
        return 1
    rules = hd_rules()
    plan = make_plan({}, install, state, rules)
    LOG.say('HD textures: %d files to remove from %s.'
            % (len(plan.remove), os.path.join(install, HD_INSTALL)))
    if plan.kept_changed:
        LOG.say('  %d were edited here, so they stay.' % len(plan.kept_changed))
    if args.check:
        LOG.say('  Check only (--check): nothing was changed.')
        return 0
    if interactive and not ask_yes('Remove them?', default=True):
        LOG.say('Stopped: nothing was changed.')
        return 1
    refuse_if_running(install)
    apply_plan(plan, hd_source(args, cache), install, hd_dir, state, {}, {'kind': 'none'})
    try:
        os.remove(state.path)
    except OSError:
        pass
    LOG.say('The HD textures are gone. The game uses its own textures again.')
    return 0


def parse_args(argv):
    p = argparse.ArgumentParser(
        prog='H9XASH-Updater',
        description='Installs H9XASH and keeps it up to date, copying only the files that changed. '
                    'Player files (config.cfg, user_id.ini, device_id.ini, networking.ini, saves, '
                    'screenshots, logs, histories, downloads, sprays) are never touched.')
    p.add_argument('--dir', help='the H9XASH folder (default: H9XASH beside this program, or this '
                                 'program\'s own folder when it is an H9XASH folder)')
    p.add_argument('--cache', help='the download cache (default: <folder>-updater-cache beside it)')
    p.add_argument('--source', choices=('web', 'git', 'zip'), default='web',
                   help='web (default): the published build from havoc9.org, only the files that changed; '
                        'git: the latest commit of the git repository, for developers (needs Git and Git LFS); '
                        'zip: the published H9XASH.zip, downloaded whole')
    p.add_argument('--web-url', default=WEB_URL, help='the published files (default %(default)s)')
    p.add_argument('--repo', default=REPO_URL, help='git repository (default %(default)s)')
    p.add_argument('--branch', default=BRANCH, help='git branch (default %(default)s)')
    p.add_argument('--zip-url', default=ZIP_URL, help='published ZIP (default %(default)s)')
    p.add_argument('--check', action='store_true', help='show what an update would change, change nothing')
    p.add_argument('--check-json', metavar='FILE',
                   help='for the game\'s menu: compare the folder with the published build and write the counts to FILE '
                        '(new, changed, removed files, the bytes to download, the build), changing nothing else; it asks '
                        'nothing, takes no lock and runs while the game does')
    p.add_argument('--repair', action='store_true',
                   help='read every file of the game in full and put back what is missing, damaged or changed (without '
                        'it, a file whose size and time did not change since the last update is taken as unchanged)')
    p.add_argument('--rollback', action='store_true', help='undo the last update')
    p.add_argument('--status', action='store_true', help='show what is installed, and the account link')
    p.add_argument('--link', action='store_true', help='link this install to a havoc9.org account')
    p.add_argument('--link-site', default=h9link.SITE,
                   help='the site to link with (default %(default)s; for a test, a local h9web such as '
                        'http://127.0.0.1:8090, as the game\'s cl_h9_site)')
    p.add_argument('--skip-link', action='store_true', help='do not ask about the account')
    p.add_argument('--yes', '-y', action='store_true', help='ask nothing (the account step is skipped '
                                                              'unless --link is given)')
    p.add_argument('--force', action='store_true', help='install into a folder that holds other files')
    p.add_argument('--no-pause', action='store_true', help='do not wait for Enter at the end')
    p.add_argument('--silent', action='store_true',
                   help='no window and no output: asks nothing, and what it does is in updater.log only')
    p.add_argument('--no-color', action='store_true',
                   help='plain text only (colour is used only in a console that shows it; NO_COLOR works too)')
    p.add_argument('--hd', action='store_true',
                   help='also install the optional HD textures into ts\\materials, or update '
                        'them. Once installed they are kept up to date without this')
    p.add_argument('--no-hd', action='store_true',
                   help='do not ask about the HD textures and do not update them')
    p.add_argument('--hd-remove', action='store_true',
                   help='remove the HD textures this updater installed')
    p.add_argument('--hd-only', action='store_true',
                   help='install or update the HD textures alone, not the game (the game menu\'s Update Game: HD textures)')
    p.add_argument('--wait-pid', type=int, default=0,
                   help='first wait until this process has ended (the game that started the update), at most 120 seconds')
    p.add_argument('--launch', action='store_true',
                   help='start the game from the folder when the update is over, whether it worked or not')
    p.add_argument('--prepare', metavar='FILE',
                   help='for the game\'s update screen: download what the update needs while the game runs, change nothing, and '
                        'write how far it is to FILE')
    p.add_argument('--mods', choices=('check', 'install', 'removed'),
                   help='for the game\'s Browse Content: look at the mod release in <folder>/ts_mods/.job/package.json, or '
                        'download it too and put it in ts_mods, or look at the list of mods taken down in removed.txt '
                        'there; how it goes is in state.txt beside it. It asks nothing and '
                        'touches nothing outside ts_mods')
    p.add_argument('--mod', type=int, default=0, help='with --mods: the mod\'s number on havoc9.org')
    p.add_argument('--mod-version', type=int, default=0, help='with --mods: the release\'s number')
    p.add_argument('--mods-in-use', default='', help='with --mods: the mod\'s releases the running game reads, as 3,4')
    p.add_argument('--game-pid', type=int, default=0, help='with --mods: stop when this process has ended')
    p.add_argument('--hd-url', default=None,
                   help='where the HD textures are published (default: hd/ under --web-url)')
    p.add_argument('--version', action='version', version='H9XASH-Updater ' + VERSION)
    return p.parse_args(argv)


def wait_for_pid(pid, seconds=120):
    """Waits until the process has ended (the game that started this update closes itself), at most `seconds`."""
    if pid <= 0:
        return
    LOG.say('Waiting for the game to close...')
    if os.name == 'nt':
        try:
            SYNCHRONIZE = 0x00100000
            handle = ctypes.windll.kernel32.OpenProcess(SYNCHRONIZE, False, pid)
            if handle:
                ctypes.windll.kernel32.WaitForSingleObject(handle, int(seconds * 1000))
                ctypes.windll.kernel32.CloseHandle(handle)
            return
        except (AttributeError, OSError):
            pass
    end = time.time() + seconds
    while time.time() < end:
        try:
            os.kill(pid, 0)
        except OSError:
            return
        time.sleep(0.5)


LATE_WAIT = 300


def wait_for_folder(install):
    """After --wait-pid: while a program still runs from the folder, says which and waits, at most LATE_WAIT seconds."""
    end = time.time() + LATE_WAIT
    said = None
    while time.time() < end:
        running = processes_in(install)
        if not running:
            return
        names = ' and '.join(sorted(set(os.path.basename(p) for _, p in running)))
        if names != said:
            LOG.say('Waiting for %s to close (it runs from %s)...' % (names, install))
            said = names
        time.sleep(1.0)


def game_running(install):
    """Whether the game runs from the folder now (then --launch starts no second copy of it)."""
    return any(os.path.basename(p).lower() == GAME_EXE.lower() for _, p in processes_in(install))


GAME_LAUNCHER = 'h9xash.bat' if os.name == 'nt' else 'h9xash.sh'
# Tried first: the launcher with the raised limits (h9xash.bat +exec autoexec.cfg, which runs the player's userconfig.cfg)
GAME_LAUNCHERS = (('h9xash_raiselimits.bat', 'h9xash.bat') if os.name == 'nt' else ('h9xash_raiselimits.sh', 'h9xash.sh'))


def launch_command(install):
    """How the game is started again: through its launcher (h9xash.bat, h9xash.sh), as a player starts it, which runs the
    folder's setup scripts and gives the game its arguments (-game ts, -console, the port). The game's file alone would load
    the engine's default game folder, which H9XASH has not, and stop with an engine error. Without a launcher: the game's
    file with -game ts. (command, Windows creation flags), or (None, 0) when neither is there."""
    launcher = next((os.path.join(install, n) for n in GAME_LAUNCHERS if os.path.isfile(os.path.join(install, n))), '')
    if launcher:
        if os.name == 'nt':
            # its own console window, as a double-click gives it; CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP
            return [os.environ.get('ComSpec') or 'cmd.exe', '/c', launcher], 0x00000010 | 0x00000200
        return ['/bin/sh', launcher], 0
    exe = os.path.join(install, GAME_EXE)
    if os.path.isfile(exe):
        return [exe, '-game', 'ts'], (0x00000008 | 0x00000200 if os.name == 'nt' else 0)  # DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP
    return None, 0


def launch_game(install):
    """Starts the game again from the folder (--launch), apart from this program, which then ends."""
    cmd, flags = launch_command(install)
    if not cmd:
        LOG.say('Neither %s nor %s is in %s: start the game yourself.' % (GAME_LAUNCHER, GAME_EXE, install), 'warn')
        return
    if game_running(install):
        LOG.say('The game is still running: it is not started a second time.')
        return
    LOG.say('Starting the game (%s)...' % os.path.basename(cmd[-1] if cmd[-1] != 'ts' else cmd[0]))
    try:
        subprocess.Popen(cmd, cwd=install, creationflags=flags, close_fds=True)
    except OSError as e:
        LOG.say('The game did not start (%s): start it yourself.' % e, 'warn')


# Files the release writes its own way (stage-h9xash.ps1: the changelog made again, the lines with player ids taken out), so the
# ones of a source checkout never match it. For --check-json there they are no work of the developer's.
RELEASE_WRITES = ('changelog.txt', 'rcbot/bot_users.ini', 'ts/addons/rcbot/bot_users.ini', 'ts/addons/amxmodx/configs/users.ini')
# Files the game writes again by itself while it is played: the engine its two .scr, AMX Mod X the commands it knows, RCBot its profiles.
GAME_WRITES = re.compile(r'ts/(user|settings)\.scr$|ts/addons/amxmodx/configs/cmdaccess\.ini$|(ts/addons/)?rcbot/(botprofiles/)?[^/]+\.rld$')


def differs_by_itself(rel, sha, owned, dev):
    """--check-json: whether a file that is not the release's (hash sha) is so without anybody's doing, and no reason to offer a
    repair. owned: what installed.json has of it. One that the release changed since the last install is an update, and counts."""
    name = rel.replace('\\', '/').lower()
    if dev and name in RELEASE_WRITES:
        return True
    return bool(GAME_WRITES.match(name)) and (dev or not owned or owned[3] == sha)


def run_check_json(args, install, cache, state_dir):
    """--check-json: the game's menu asks whether there is an update and how big, or whether the folder's files differ
    from its build. Read-only (the manifest's cache aside): no lock, no sweep, no log, nothing installed, so it can run
    while the game does and never stands in the way of an update. Every value is a string, for the engine's small
    reader (cl_h9update.c). Written whole, under another name first."""
    out = {'format': '1', 'ok': '0'}
    parent = os.path.dirname(os.path.abspath(install))
    if git_checkout_root(install) or os.path.isdir(os.path.join(parent, 'xash3d-h9-patches')) or \
            os.path.isfile(os.path.join(parent, 'export.bat')):
        out['dev'] = '1'  # files that differ are the developer's own work: the game says Ahead of Update, not Repair Game
    try:
        j = read_journal(state_dir) if os.path.isdir(state_dir) else None
        if j and not j[2]:
            out['unfinished'] = '1'
        source = choose_source(args, cache)
        os.makedirs(cache, exist_ok=True)
        source.sync()
        release, rules = read_release(source, cache)
        state = State(state_dir)
        plan = make_plan(release, install, state, rules, known=source.known)
        dev = bool(out.get('dev'))
        itself = {x[0] for x in plan.replace if differs_by_itself(x[0], x[2], state.files.get(x[0].lower()), dev)}
        plan.replace = [x for x in plan.replace if x[0] not in itself]
        plan.overwritten_changed = [rel for rel in plan.overwritten_changed if rel not in itself]
        info = source.info or {}
        out.update({'ok': '1', 'build': str(info.get('build') or ''), 'published': str(info.get('published') or ''),
                    'installed_build': str((state.source or {}).get('build') or ''),
                    'installed_published': str((state.source or {}).get('published') or ''),
                    'new': str(len(plan.add)), 'changed': str(len(plan.replace)), 'removed': str(len(plan.remove)),
                    'edited': str(len(plan.overwritten_changed)), 'bytes': str(plan.copy_bytes()),
                    'checked': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())})
    except Exception as e:  # anything: the game only needs to know the check said nothing
        out['error'] = re.sub(r'[^ -~]', '?', str(e))[:200]
    path = os.path.abspath(args.check_json)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + '.tmp'
    with open(tmp, 'w', encoding='ascii') as f:
        json.dump(out, f, indent=1, sort_keys=True)
    os.replace(tmp, path)
    LOG.say('written: ' + path)
    return 0 if out['ok'] == '1' else 1


def write_small_json(path, out):
    """What the game reads: every value a string, plain ASCII, written whole under another name first."""
    path = os.path.abspath(path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.tmp', 'w', encoding='ascii') as f:
        json.dump({k: re.sub(r'[^ -~]', '?', str(v)).replace('"', "'").replace('\\', '/')[:200] for k, v in out.items()}, f, indent=1, sort_keys=True)
    for _ in range(20):
        try:
            os.replace(path + '.tmp', path)
            return
        except PermissionError:  # the game reads it this very moment
            time.sleep(0.05)


def run_prepare(args, install, cache, state_dir):
    """--prepare FILE: the game shows an update on a screen of its own. While it runs, this downloads everything the update
    needs into the cache and changes no file of the game; the update that follows once the game has closed finds it there. FILE
    says how far it is: step (compare, download, ready, none, failed), what (game, hd), done and total in bytes, file and
    files, error; and log1 to log6, the last lines of what was done, the newest last: the files by name."""
    last = [0.0]
    log = []

    def line(text):
        if not log or log[-1] != text:
            log.append(text)
            del log[:-6]

    def size_text(n):
        return '%.1f MB' % (n / 1048576.0) if n >= 1048576 else '%d KB' % max(1, (n + 1023) // 1024)

    def file_line(rel, size):
        rel = rel.replace('\\', '/')
        line('%s   %s' % (rel if len(rel) <= 60 else '...' + rel[-57:], size_text(size)))

    def count(n, word='file'):
        return '%d %s%s' % (n, word, '' if n == 1 else 's')

    def tell(step, force=True, **more):
        if force or time.monotonic() - last[0] >= 0.2:
            last[0] = time.monotonic()
            write_small_json(args.prepare, dict(more, format=1, step=step, **{'log%d' % k: t for k, t in enumerate(log, 1)}))

    def one(what, source, rules, release_of, folder, known):
        line('Asking havoc9.org for the newest %s' % ('HD textures' if what == 'hd' else 'build'))
        tell('compare', what=what)
        source.sync()
        release, rules = release_of(source, rules)
        info, manifest = source.info or {}, getattr(source, 'manifest', None) or {}
        if what == 'game' and info.get('build'):
            line('The newest build is %s%s, of %s' % (info['build'], manifest.get('patch') or '', str(info.get('published') or '?')[:10]))
        plan = make_plan(release, install, State(folder), rules, args.repair, known(source),
                         lambda n, files: tell('compare', False, what=what, file=n, files=files))
        items, size = plan.add + plan.replace, plan.copy_bytes()
        line('%s compared: %d new, %d changed, %d to remove' % (count(len(release)), len(plan.add), len(plan.replace), len(plan.remove)))
        if plan.mine:
            line('Your own settings stay as they are: %s' % count(len(plan.mine)))
        free = shutil.disk_usage(install).free
        if free < size * 2 + 64 * 1048576:
            raise UpdaterError('not enough free space on the drive of the game: %s needed, %s free' % (mb(size * 2 + 64 * 1048576), mb(free)))
        if items:
            tell('download', what=what, done=0, total=size, file=1, files=len(items))

            def on_fetch(done, total, k, n, rel, size):
                file_line(rel, size)
                tell('download', False, what=what, done=done, total=total, file=k, files=n)
            source.on_fetch = on_fetch
            source.on_have = lambda n: line('%s here already, from the last try' % count(n)) if n else None
            source.fetch(items)
            line('Everything is here: %s, %s' % (count(len(items)), size_text(size)))
        return not plan.empty()

    try:
        if args.source != 'web':
            raise UpdaterError('--prepare is for the web source')
        os.makedirs(state_dir, exist_ok=True)
        LOG.attach(os.path.join(state_dir, 'updater.log'))
        LOG.note('H9XASH-Updater %s: %s' % (VERSION, ' '.join(sys.argv[1:])))
        os.makedirs(cache, exist_ok=True)
        some = False
        if not args.hd_only:
            some = one('game', choose_source(args, cache), None, lambda s, r: read_release(s, cache), state_dir, lambda s: s.known)
        # the pack of a linked account only: without the link, the update itself asks for it
        if not args.no_hd and (args.hd or args.hd_only or hd_installed(state_dir)) and \
                (not h9link.supported() or h9link.status(install)[0] == 'linked'):
            some = one('hd', hd_source(args, cache), hd_rules(), lambda s, r: (s.release(r), r), os.path.join(state_dir, HD_STATE),
                       lambda s: None) or some
        tell('ready' if some else 'none')
        return 0
    except Exception as e:  # anything: the game says why, and nothing was changed
        LOG.say('Stopped: %s' % e)
        tell('failed', error=e)
        return 1


def run(args):
    interactive = not args.yes and sys.stdin is not None and sys.stdin.isatty()
    if args.check_json:
        args.check = args.yes = args.skip_link = args.no_hd = args.no_pause = True
        args.hd = args.hd_only = args.launch = False
        args.wait_pid = 0
        args.force = True  # it changes nothing, so a developer's folder in a source checkout may be compared too ("dev")
        install, cache = choose_install_dir(args, False)
        return run_check_json(args, install, cache, os.path.join(install, STATE_DIR))
    if args.prepare:
        args.yes, args.launch, args.wait_pid = True, False, 0
        install, cache = choose_install_dir(args, False)
        return run_prepare(args, install, cache, os.path.join(install, STATE_DIR))
    if args.mods:
        args.no_pause, args.launch = True, False
        if not args.dir or args.mods != 'removed' and not (0 < args.mod <= h9mods.MAX_ID and 0 < args.mod_version <= h9mods.MAX_ID):
            raise UpdaterError('--mods needs --dir, --mod and --mod-version.')
        return h9mods.run(args.dir, args.mods, args.mod, args.mod_version,
                          [int(n) for n in args.mods_in_use.split(',') if n.isdigit()], args.game_pid)
    print(paint('H9XASH-Updater %s' % VERSION, 'head'))
    print()
    if args.hd_only:
        args.hd = True
        args.no_hd = False
    if args.wait_pid:
        wait_for_pid(args.wait_pid)
    install, cache = choose_install_dir(args, interactive)
    if args.wait_pid:
        wait_for_folder(install)
    sweep_aside(install)
    state_dir = os.path.join(install, STATE_DIR)
    if (args.status or args.rollback or args.hd_remove) and not os.path.isdir(state_dir):
        LOG.say('The updater has not installed anything in %s yet.' % install)
        return 0 if args.status else 1
    os.makedirs(state_dir, exist_ok=True)
    LOG.attach(os.path.join(state_dir, 'updater.log'))
    LOG.note('H9XASH-Updater %s: %s' % (VERSION, ' '.join(sys.argv[1:]) or '(no options)'))
    LOG.note('folder %s, cache %s' % (install, cache))
    with FolderLock(state_dir):
        j = read_journal(state_dir)
        if j and not j[2]:
            refuse_if_running(install)
            LOG.say('The last update did not finish (the updater was closed or the PC went off).')
            LOG.say('Putting every file back as it was before it...')
            undo(install, state_dir)
            LOG.say()
        if args.status:
            return show_status(install, cache, state_dir)
        if args.rollback:
            return run_rollback(install, state_dir, interactive)
        if args.hd_remove:
            return hd_remove(args, install, cache, state_dir, interactive)
        account_step(args, install, state_dir, interactive)
        LOG.say()
        rc = 0 if args.hd_only else run_update(args, install, cache, state_dir, interactive)
        if rc == 0:
            # after the client, so a fresh install has its ts folder before the textures
            # land in it, and so a failure here never leaves the game itself half updated
            rc = hd_step(args, install, cache, state_dir, interactive)
        return rc


def shows_checks(install):
    """updater.ini, [window] game_checks: a number that is not 0 shows the game's background checks in a window."""
    try:
        return int(str(prefs_get(install, 'window', 'game_checks', '0')).strip()) != 0
    except ValueError:
        return False


def hide_own_console():
    """Hides the console window when it is this program's own. The game starts its background checks without a window, but
    a program that starts them again its own way (a security program looking at a new file) gives them one. A console the
    player typed the command in has that shell in it as well, and stays."""
    if os.name != 'nt':
        return False
    try:
        k, u = ctypes.windll.kernel32, ctypes.windll.user32
        k.GetConsoleWindow.restype = ctypes.c_void_p
        window = k.GetConsoleWindow()
        # the one-file exe is two processes: the one that unpacks it, and this one
        own = 2 if getattr(sys, 'frozen', False) else 1
        if not window or k.GetConsoleProcessList((ctypes.c_ulong * 8)(), 8) > own:
            return False
        u.ShowWindow(ctypes.c_void_p(window), 0)  # SW_HIDE
        return True
    except (AttributeError, OSError):
        return False


LAUNCH_PAUSE = 15
RESULT_NAME = 'result.json'  # what came of an update the game started


def main(argv=None):
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(errors='replace')
    argv = sys.argv[1:] if argv is None else argv
    pause = not argv and getattr(sys, 'frozen', False)
    args = parse_args(argv)
    if args.silent:
        # what it says goes to updater.log alone; the questions have the answers --yes gives them
        hide_own_console()
        sys.stdout = open(os.devnull, 'w', encoding='utf-8')
        args.yes = args.no_pause = args.no_color = True
    elif (args.check_json or args.mods or args.prepare) and not (args.dir and shows_checks(os.path.abspath(args.dir))):
        hide_own_console()
    elif os.name == 'nt':
        try:
            ctypes.windll.kernel32.SetConsoleTitleW('H9XASH Updater')
        except (AttributeError, OSError):
            pass
    h9color.enable(not args.no_color)
    pause = pause and not args.no_pause
    install_for_launch, why = None, ''
    try:
        rc = run(args)
    except UpdaterError as e:
        why = str(e)
        LOG.say()
        LOG.say('Stopped: %s' % e, 'err')
        rc = 1
    except KeyboardInterrupt:
        LOG.say()
        LOG.say('Stopped (Ctrl+C).', 'warn')
        rc = 1
    except Exception as e:
        why = '%s: %s' % (type(e).__name__, e)
        LOG.say()
        LOG.say('Stopped by an unexpected error:', 'err')
        LOG.say(traceback.format_exc().rstrip())
        rc = 2
    if args.launch:
        try:
            install_for_launch, _ = choose_install_dir(args, False)
        except Exception:
            install_for_launch = None
        if install_for_launch:
            # with --silent nobody saw it: the game's menu says it (cl_h9update.c)
            if args.silent and os.path.isdir(os.path.join(install_for_launch, STATE_DIR)):
                try:
                    write_small_json(os.path.join(install_for_launch, STATE_DIR, RESULT_NAME), {'format': 1, 'ok': int(rc == 0), 'error': why})
                except OSError as e:
                    LOG.note('%s: %s' % (RESULT_NAME, e))
            if rc != 0 and not args.silent:
                # the reason stays on the screen a moment before the game covers it; the menu still offers the update
                LOG.say('The game starts again in %d seconds, as it was.' % LAUNCH_PAUSE)
                time.sleep(LAUNCH_PAUSE)
            launch_game(install_for_launch)
    LOG.close()
    if pause:
        try:
            input('\nPress Enter to close.')
        except (EOFError, KeyboardInterrupt):
            pass
    return rc


if __name__ == '__main__':
    sys.exit(main())
