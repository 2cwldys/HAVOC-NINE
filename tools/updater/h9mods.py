"""h9mods.py -- mods from havoc9.org for the game's Browse Content: checks one, asks nothing itself, downloads and puts it in place.
Also the list of mods that were taken down: who signed it.

The game starts this hidden, as H9XASH-Updater --mods check, and after the player's Yes as --mods install (docs/MODS_BRIDGE.txt,
sections 4, 5 and 7). Before it does, it has written what havoc9.org said about the release into <game>/ts_mods/.job/package.json.
What this finds goes into <game>/ts_mods/.job/state.txt, one "key value" on a line, which the game reads a few times a second:

  step      checking, ask (check is over: the question may be put), fetching, placing, done, stopped, failed
  id version name label host size fetch files older have    what the question says; all of it from the signed texts
  game      which HAVOC 9 its author says it is for ("1.75", "1.75 to 1.80"); from havoc9.org, to show only
  percent   while fetching
  why       in plain words, after failed

--mods removed looks at the taken-down list, which the game has put into <game>/ts_mods/.job/removed.txt, and writes the numbers of the
mods that are here and on it, with the reason, into .job/gone.txt ("17 why"). It deletes nothing: the game has the one routine for that.

The release itself is DeltaPatcher's (tools/deltapatcher, github.com/2cwldys/deltapatcher): its manifest, its signature, its download,
its resume and its checks are the code of that repository. Here is only what is HAVOC 9's own round it:

  - whose mod this number is: the AUTHOR text, which havoc9.org gives for a mod that an admin approved there, names the author's key and
    the mod's name; the manifest has to be signed by that key and carry that name;
  - a release older than the newest one accepted here is offered as OLDER, never as an update;
  - which files a mod may hold and what they may be called (what is in them is DeltaPatcher's file check: a model or a map made to lead
    out of itself, and what ClamAV finds where the player's PC has it);
  - the author's host: https, a public address, no redirect;
  - the folders: ts_mods/.job/<id>-<version>/ while it is built, then ts_mods/<id>/<version>/ in one step. The release in use stays as it
    is until then, and after it, for going back. Nothing outside ts_mods/ is written, and no link is followed.

The engine fetches what havoc9.org says over https with the certificate checked, from that one address (engine-h9-mods.patch). That is what
makes an approval an approval: there is no key of HAVOC 9 to build in.
"""
import base64
import binascii
import calendar
import hashlib
import http.client
import ipaddress
import json
import os
import re
import shutil
import socket
import ssl
import stat
import struct
import sys
import threading
import time
import urllib.parse
import urllib.request
import zlib

import h9tls

HERE = os.path.dirname(os.path.abspath(__file__))
MODS = 'ts_mods'
JOB = '.job'
KNOWN = 'known.txt'          # what has been accepted here; it stays when a mod goes
MAX_PACKAGE = 4 << 20
MAX_MANIFEST = 2 << 20
MAX_FILES = 20000
MAX_PATH = 63
MAX_ID = 2147483647

NOT_BUILT_IN = 'This copy of the game was built without the part that fetches mods.'


class Refused(Exception):
    """Not this release, and why, in words for the player."""


def deltapatcher():
    """DeltaPatcher's client, manifest, signing and source modules; Refused when this build has none (the submodule was not fetched)."""
    try:
        from deltapatcher import client, manifest, signing, source
    except ImportError:
        base = os.path.join(os.path.dirname(HERE), 'deltapatcher')
        if getattr(sys, 'frozen', False) or not os.path.isfile(os.path.join(base, 'deltapatcher', 'client.py')):
            raise Refused(NOT_BUILT_IN)
        sys.path.insert(0, base)
        from deltapatcher import client, manifest, signing, source
    return client, manifest, signing, source


# ---- text ---------------------------------------------------------------------------------------------------------------------------

def game_text(s, most):
    """What the game can show: plain ASCII, nothing that ends a quoted word or colours the rest."""
    s = re.sub(r'[^\x20-\x7e]|["%;^\\$]', '', str(s))
    return re.sub(r'\s+', ' ', s).strip()[:most].strip()


def is_game_text(s, most):
    return isinstance(s, str) and 0 < len(s) <= most and game_text(s, most) == s


# ---- folders ------------------------------------------------------------------------------------------------------------------------

def is_link(path):
    """A symbolic link, a junction or any other reparse point."""
    try:
        st = os.lstat(path)
    except OSError:
        return False
    return stat.S_ISLNK(st.st_mode) or bool(getattr(st, 'st_file_attributes', 0) & 0x400)


def real_dir(path, make=False):
    """path as a folder that is one and not a link to one."""
    if make and not os.path.lexists(path):
        os.mkdir(path)
    if is_link(path) or not os.path.isdir(path):
        raise Refused('%s is not a plain folder.' % os.path.basename(path))
    return path


def again(what, *args):
    """A rename or a removal that an antivirus or the game's look at the file may hold up for a moment."""
    for left in range(20, -1, -1):
        try:
            return what(*args)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.15)


def drop_tree(path):
    """The folder and what is in it. A link in it goes, what it leads to stays (shutil.rmtree)."""
    if not os.path.lexists(path):
        return True
    if is_link(path):
        try:
            os.rmdir(path) if os.path.isdir(path) and os.name == 'nt' else os.remove(path)
        except OSError:
            return False
        return True

    def writable(func, p, _exc):
        try:
            os.chmod(p, stat.S_IWRITE | stat.S_IREAD)
            func(p)
        except OSError:
            pass
    if sys.version_info >= (3, 12):
        shutil.rmtree(path, onexc=writable)
    else:
        shutil.rmtree(path, onerror=writable)
    return not os.path.lexists(path)


def write_whole(path, data):
    tmp = path + '.new'
    if is_link(tmp) or is_link(path):
        raise Refused('%s is a link.' % os.path.basename(path))
    with open(tmp, 'wb') as f:
        f.write(data)
    again(os.replace, tmp, path)


def read_text(path, most=65536):
    """A small text; '' when there is none."""
    if is_link(path):
        return ''
    try:
        with open(path, 'rb') as f:
            return f.read(most).decode('ascii', 'replace')
    except OSError:
        return ''


def read_lines(path):
    """{key: value} of a text of "key value" lines."""
    out = {}
    for line in read_text(path).splitlines():
        key, _, value = line.partition(' ')
        if key and value and key not in out:
            out[key] = value.strip()
    return out


def whole(text, most=MAX_ID):
    """A whole number from 1 to most, or 0."""
    return int(text) if re.fullmatch(r'[1-9][0-9]{0,11}', str(text or '')) and int(text) <= most else 0


class Known(object):
    """ts_mods/known.txt: for each mod the serial of its AUTHOR text and the "published" of its newest release that were accepted here; and,
    with 0 for the mod, the serials of the taken-down list and of its key."""

    def __init__(self, mods):
        self.path = os.path.join(mods, KNOWN)
        self.rows = {}
        for line in read_text(self.path, 4 << 20).splitlines():
            m = re.fullmatch(r'(author|newest|listkey|removed) (\d{1,10}) (\d{1,12})', line.strip())
            if m:
                self.rows[m.group(1), int(m.group(2))] = int(m.group(3))

    def get(self, what, mod):
        return self.rows.get((what, mod), 0)

    def raise_to(self, what, mod, number):
        self.rows[what, mod] = max(number, self.get(what, mod))

    def save(self):
        write_whole(self.path, ''.join('%s %d %d\n' % (w, m, n) for (w, m), n in sorted(self.rows.items())).encode('ascii'))


# ---- the signed texts ----------------------------------------------------------------------------------------------------------------

_AUTHOR = re.compile(r'H9MODS-AUTHOR 1\nmod ([1-9][0-9]{0,9})\nserial ([1-9][0-9]{0,9})\nname ([\x20-\x7e]{1,60})\n'
                     r'key ed25519:([A-Za-z0-9+/]{43}=)\n(sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)\n)')


def key_id(raw):
    return hashlib.sha256(raw).hexdigest()[:16]


def signed_by(text, end, keyid, sig, raw, signing):
    """Whether the first `end` characters of text are signed by the key raw."""
    try:
        return keyid == key_id(raw) and signing.verify(raw, text[:end].encode('ascii'), base64.b64decode(sig, validate=True))
    except (ValueError, binascii.Error):
        return False


def read_author(text, mod, signing):
    """(serial, name, the author's key as raw bytes) of an AUTHOR text for this mod: havoc9.org's word that it is approved."""
    m = _AUTHOR.fullmatch(text) if isinstance(text, str) else None
    if not m or int(m.group(1)) != mod or not is_game_text(m.group(3), 60):
        raise Refused('havoc9.org gave no approval for this mod.')
    return int(m.group(2)), m.group(3), signing.parse_key(m.group(4))


_LISTKEY = re.compile(r'H9MODS-LISTKEY 1\nserial ([0-9]{1,10})\nissued [0-9]{1,12}\nkey ([0-9a-f]{16}) ([A-Za-z0-9+/]{43}=)\n'
                      r'(sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)\n)\n')
_REMOVED = re.compile(r'H9MODS-REMOVED 1\nserial ([0-9]{1,10})\nissued [0-9]{1,12}\n((?:gone [1-9][0-9]{0,9} [0-9]{1,12} [\x20-\x7e]{1,120}\n)*)'
                      r'(sig ([0-9a-f]{16}) ([A-Za-z0-9+/]{86}==)\n)')


def read_removed(text, known, signing):
    """{mod: why} of havoc9.org's taken-down list: whole, signed by the key it comes with, and not older than one that was accepted here
    before."""
    k = _LISTKEY.match(text)
    if not k:
        raise Refused('The list of removed mods could not be read.')
    raw, rest = base64.b64decode(k.group(3)), text[k.end():]
    m = _REMOVED.fullmatch(rest)
    if k.group(2) != key_id(raw) or not m or not signed_by(rest, m.start(3), m.group(4), m.group(5), raw, signing):
        raise Refused('The list of removed mods is not signed with its key.')
    if int(k.group(1)) < known.get('listkey', 0) or int(m.group(1)) < known.get('removed', 0):
        raise Refused('The list of removed mods is an old one.')
    known.raise_to('listkey', 0, int(k.group(1)))
    known.raise_to('removed', 0, int(m.group(1)))
    out = {}
    for line in m.group(2).splitlines():
        _gone, mod, _at, why = line.split(' ', 3)
        if whole(mod):
            out[int(mod)] = game_text(why, 120) or 'no reason was given'
    return out


# ---- what a mod may hold (the same rules as h9web/modules/mods/rules.js and engine/common/h9_mods.c) --------------------------------------

_PICTURES = ('.tga', '.png', '.bmp')
_FOLDERS = (('maps/', ('.bsp', '.txt')), ('mapconfigs/', ('.cfg',)), ('models/', ('.mdl',)), ('sound/', ('.wav', '.mp3', '.ogg')), ('sprites/', ('.spr',)),
            ('materials/', _PICTURES), ('gfx/env/', _PICTURES), ('gfx/h9maps/', _PICTURES), ('media/', ('.mp3', '.ogg')))
_DEVICE = re.compile(r'(con|prn|aux|nul|com[1-9]|lpt[1-9]|conin\$|conout\$)', re.I)
_KIND = 'not a kind of file a mod may hold here'
_NOT_CONTENT = (b'MZ', b'\x7fELF', b'#!', b'PK\x03\x04', b'Rar!', b'7z\xbc\xaf', b'PACK')


def path_problem(path):
    """Why this path may not be in a mod, or None."""
    if not isinstance(path, str) or not path or len(path) > MAX_PATH:
        return 'its path is longer than %d characters' % MAX_PATH
    if not re.fullmatch(r"[A-Za-z0-9_\-.+()!'&, /]+", path):
        return 'a name with characters that are not allowed'
    for part in path.split('/'):
        if not part or part in ('.', '..') or part[0] == ' ' or part[-1] in '. ' or _DEVICE.fullmatch(part.split('.')[0].strip()) or \
                re.fullmatch(r'\.?deltap(atcher|~\d+)', part, re.I):
            return 'a name that is not allowed'
    low = path.lower()
    ext = os.path.splitext(low.rsplit('/', 1)[-1])[1]
    if low == 'maps/mapcycle.txt':
        return _KIND
    if '/' not in low:
        return None if ext == '.wad' else _KIND
    for folder, types in _FOLDERS:
        if low.startswith(folder) and ext in types:  # folders inside them are free: maps/ships holds ships
            return None
    return _KIND


def own_names(game):
    """The game's own maps, map texts, map configs (those in folders inside too) and .wad files, in lower case: a mod may not take their
    place."""
    out = set()
    for base in ('ts', 'valve'):
        top = os.path.join(game, base)
        for folder, types in (('maps', ('.bsp', '.txt')), ('mapconfigs', ('.cfg',))):
            for root, _folders, names in os.walk(os.path.join(top, folder)):
                inside = os.path.relpath(root, top).replace(os.sep, '/').lower() + '/'
                out.update(inside + n.lower() for n in names if n.lower().endswith(types))
        try:
            out.update(n.lower() for n in os.listdir(top) if n.lower().endswith('.wad'))
        except OSError:
            pass
    return out


def check_files(man, own):
    if not man.files:
        raise Refused('The release holds no files.')
    if len(man.files) > MAX_FILES:
        raise Refused('The release holds more than %d files.' % MAX_FILES)
    for path in sorted(man.files):
        why = path_problem(path)
        if why is None and path.lower() in own:
            why = 'the game has a file of this name'
        if why:
            raise Refused('This mod is refused. %s: %s.' % (game_text(path, 70) or 'A file', why))


def published(text):
    """Unix seconds of a manifest's "published"."""
    m = re.fullmatch(r'(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)(\.\d+)?Z', text if isinstance(text, str) else '')
    try:
        return calendar.timegm(time.strptime(m.group(1), '%Y-%m-%dT%H:%M:%S'))
    except (AttributeError, ValueError):
        raise Refused('The release does not say when it was made.')


def good_preview(text):
    """The PNG's bytes when it is one the menu can show, at most 400 x 400, else None: a missing picture never stops a mod."""
    try:
        data = base64.b64decode(text, validate=True) if isinstance(text, str) and len(text) < 400000 else b''
    except (ValueError, binascii.Error):
        return None
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        return None
    at, want, colour, pixels, colours = 8, 0, 0, b'', False
    while at + 12 <= len(data):
        size, kind = struct.unpack('>I4s', data[at:at + 8])
        body, end = data[at + 8:at + 8 + size], at + 12 + size
        if len(body) != size or data[end - 4:end] != struct.pack('>I', zlib.crc32(kind + body)) or (at == 8) != (kind == b'IHDR'):
            return None
        if kind == b'IHDR':
            if size != 13:
                return None
            w, h, depth, colour, packing, filtering, lace = struct.unpack('>IIBBBBB', body)
            channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(colour)
            if not 0 < w <= 400 or not 0 < h <= 400 or depth != 8 or not channels or packing or filtering or lace:
                return None
            want = h * (w * channels + 1)
        elif kind == b'PLTE':
            colours = 0 < size <= 768 and size % 3 == 0
        elif kind == b'IDAT':
            pixels += body
        elif kind == b'IEND':
            try:
                got = zlib.decompressobj().decompress(pixels, want + 1)
            except zlib.error:
                return None
            return data[:end] if len(got) == want and (colour != 3 or colours) else None
        elif not kind[0] & 0x20:
            return None  # a chunk every reader has to know, and this is none of those
        at = end
    return None


# ---- the author's host ----------------------------------------------------------------------------------------------------------------

def store_address(raw):
    """(address, host) of the folder a release is in: https, a public host with a name, nothing else in it."""
    u = urllib.parse.urlsplit(raw) if isinstance(raw, str) and re.fullmatch(r"https://[a-z0-9.-]+/[A-Za-z0-9/._~!$&'()*+,;=:@-]*", raw) else None
    if not u or len(raw) > 300 or \
            not re.fullmatch(r'(?=.{4,253}\Z)([a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,61}[a-z0-9]', u.netloc) or \
            re.search(r'\.(local|localhost|internal|lan|home|arpa|test|invalid|example)$', u.netloc) or \
            not u.path.endswith('/') or any(p in ('', '.', '..') for p in u.path[1:-1].split('/') if u.path != '/'):
        raise Refused('The address of this mod is not one the game may use.')
    return raw, u.netloc


def is_public(address):
    """An address anyone on the internet could be given: not this PC, not the player's own network, no tunnel to either."""
    try:
        a = ipaddress.ip_address(address.split('%')[0])
    except ValueError:
        return False
    if a.version == 6:
        inner = a.ipv4_mapped or a.sixtofour or (a.teredo or (None, None))[1]
        if inner is None and a in ipaddress.ip_network('64:ff9b::/96'):
            inner = ipaddress.ip_address(int(a) & 0xffffffff)
        if inner is not None:
            return is_public(str(inner))
        if a not in ipaddress.ip_network('2000::/3'):
            return False
    return a.is_global and not a.is_multicast and not a.is_reserved


def resolve(host, port):
    return [i[4][0] for i in socket.getaddrinfo(host, port, type=socket.SOCK_STREAM)]


def dial(address, port, timeout):
    return socket.create_connection((address, port), timeout)


class _Public(http.client.HTTPSConnection):
    """A connection to the very address that was looked at, so that a name cannot be pointed elsewhere in between."""

    def connect(self):
        from deltapatcher.source import SourceError
        addresses = resolve(self.host, self.port)
        if not addresses or not all(is_public(a) for a in addresses):
            raise SourceError('%s does not lead to a public address' % self.host)
        last = None
        for context in h9tls._contexts():
            for address in addresses:
                plain = None
                try:
                    plain = dial(address, self.port, self.timeout)
                    self.sock = context.wrap_socket(plain, server_hostname=self.host)
                    return
                except OSError as e:
                    last = e
                    if plain is not None:
                        plain.close()
            if not isinstance(last, ssl.SSLCertVerificationError):
                break  # the other certificate list would not help
        raise last


class _HTTPS(urllib.request.HTTPSHandler):
    def https_open(self, req):
        return self.do_open(_Public, req)


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        from deltapatcher.source import SourceError
        raise SourceError('the author\'s host sends the download on to another address, which is not allowed')


def make_source(store, manifest, signature):
    """DeltaPatcher's Source for this release: the manifest and its signature are the ones havoc9.org keeps, the files come from the
    author's host. No parts index, no torrent: only blobs/<sha256>."""
    source = deltapatcher()[3]

    class Release(source.Source):
        def __init__(self):
            source.Source.__init__(self, store)
            self.opener = urllib.request.OpenerDirector()
            for h in (_HTTPS(), _NoRedirect(), urllib.request.HTTPDefaultErrorHandler(), urllib.request.HTTPErrorProcessor()):
                self.opener.add_handler(h)

        def get_manifest(self):
            return manifest

        def get_signature(self, _sha):
            return signature

        def get_parts(self, _sha, limit=0):
            return None

        def get_file(self, _name, limit=0):
            return None

    return Release()


# ---- one job ------------------------------------------------------------------------------------------------------------------------

class Watch(object):
    """Sets .cancel when the game writes .job/stop or is gone: a download goes on the next time it is asked for."""

    def __init__(self, stopfile, pid):
        self.cancel = threading.Event()
        self.stopfile = stopfile
        self.pid = pid
        if pid and os.name == 'nt':
            import ctypes
            self.k = ctypes.WinDLL('kernel32')
            self.k.OpenProcess.restype = ctypes.c_void_p
            self.k.WaitForSingleObject.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
            self.handle = self.k.OpenProcess(0x00100000, False, pid)
        threading.Thread(target=self.run, daemon=True).start()

    def gone(self):
        if not self.pid:
            return False
        if os.name == 'nt':
            return not self.handle or self.k.WaitForSingleObject(self.handle, 0) == 0
        try:
            os.kill(self.pid, 0)
        except ProcessLookupError:
            return True
        except OSError:
            pass
        return False

    def run(self):
        while not self.cancel.is_set():
            if os.path.lexists(self.stopfile) or self.gone():
                self.cancel.set()
            time.sleep(0.2)


class Job(object):
    def __init__(self, game, mod, version, in_use=(), pid=0):
        self.game = os.path.abspath(game)
        self.mod, self.version = mod, version
        self.in_use = set(in_use)
        self.mods = real_dir(os.path.join(self.game, MODS))
        self.dir = real_dir(os.path.join(self.mods, JOB))
        self.home = os.path.join(self.mods, str(mod))
        self.pid = pid
        self.said = {'id': str(mod), 'version': str(version)}
        self.told_at = 0.0
        self.log_lines = []

    def tell(self, step, **more):
        """What the game reads."""
        self.said['step'] = step
        self.said.update((k, game_text(v, 200)) for k, v in more.items())
        write_whole(os.path.join(self.dir, 'state.txt'), ''.join('%s %s\n' % kv for kv in self.said.items() if kv[1]).encode('ascii'))
        self.told_at = time.monotonic()

    def log(self, text):
        self.log_lines.append(re.sub(r'[^\x20-\x7e\n]', '?', str(text)))

    # -- the checks, in the order of docs/MODS_BRIDGE.txt, 4.

    def check(self):
        _client, manifest, signing, _source = deltapatcher()
        path = os.path.join(self.dir, 'package.json')
        try:
            if is_link(path) or os.path.getsize(path) > MAX_PACKAGE + 65536:
                raise ValueError('not a package')
            with open(path, 'rb') as f:
                pack = json.loads(f.read().decode('utf-8'))
            raw, sig = pack['manifest'].encode('utf-8'), pack['signature'].encode('utf-8')
            if len(raw) > MAX_MANIFEST or len(sig) > 65536:
                raise ValueError('too large')
        except (OSError, ValueError, KeyError, TypeError, AttributeError, RecursionError):
            raise Refused('havoc9.org\'s answer could not be read.')

        self.known = Known(self.mods)
        self.serial, self.name, key = read_author(pack.get('author'), self.mod, signing)
        if self.serial < self.known.get('author', self.mod):
            raise Refused('havoc9.org gave an old approval for this mod.')
        try:
            signer = signing.check_sig(sig, raw)
        except (signing.SignError, TypeError, AttributeError, RecursionError):
            raise Refused('The release is not signed the way it has to be.')
        if signer != key:
            raise Refused('The release is not signed by the author of this mod.')
        self.key = signing.key_text(key)
        try:
            self.man = man = manifest.Manifest.from_json(raw)
        except (manifest.ManifestError, TypeError, AttributeError, RecursionError) as e:
            self.log(e)
            raise Refused('The release\'s list of files cannot be read.')
        if man.name != self.name:
            raise Refused('This is a release of another mod of the same author.')
        if not is_game_text(man.version, 32):
            raise Refused('The release has no version the game can show.')
        self.when = published(man.published)
        self.older = self.when < self.known.get('newest', self.mod)
        check_files(man, own_names(self.game))
        self.store, self.host = store_address(pack.get('store'))
        self.raw, self.sig, self.sha = raw, sig, hashlib.sha256(raw).hexdigest()
        self.title = game_text(pack.get('title') or '', 60) or self.name
        self.preview = good_preview(pack.get('preview'))
        # to show only, as the title: which HAVOC 9 its author says it is for, and the author's name on havoc9.org
        fits = [v if isinstance(v, str) and re.fullmatch(r'[0-9]{1,3}(\.[0-9]{1,3}){1,2}[a-z]?', v) else '' for v in (pack.get('madeFor'), pack.get('worksTo'))]
        self.fits = fits[0] + (' to ' + fits[1] if fits[0] and fits[1] and fits[1] != fits[0] else '')
        self.maker = game_text(pack.get('by') if isinstance(pack.get('by'), str) else '', 40)

        have = whole(self.record().get('version'))
        self.said.update(name=self.name, label=man.version, host=self.host, size=str(man.bytes), files=str(len(man.files)), game=self.fits,
                         older=str(int(self.older)), fetch=str(self.to_fetch()),
                         have=game_text(self.release(have).get('label', '') or have, 32) if have else '')

    # -- the taken-down list

    def removed(self):
        signing = deltapatcher()[2]
        known = Known(self.mods)
        gone = read_removed(read_text(os.path.join(self.dir, 'removed.txt'), 1 << 20), known, signing)
        known.save()
        write_whole(os.path.join(self.dir, 'gone.txt'), ''.join('%d %s\n' % (n, why) for n, why in sorted(gone.items())
                                                                if os.path.lexists(os.path.join(self.mods, str(n)))).encode('ascii'))

    # -- what is on the disk

    def record(self):
        if is_link(self.home):
            raise Refused('The folder of this mod is a link.')
        r = read_lines(os.path.join(self.home, 'record.txt'))
        return r if whole(r.get('id')) == self.mod else {}

    def release(self, version):
        return read_lines(os.path.join(self.home, '%d.txt' % version))

    def there(self):
        """The numbers of this mod's releases on the disk, the one in use first, then the one before it."""
        r = self.record()
        first = [r.get('version'), r.get('before')]
        found = [n for n in os.listdir(self.home) if whole(n) and os.path.isdir(os.path.join(self.home, n)) and
                 not is_link(os.path.join(self.home, n))] if os.path.isdir(self.home) else []
        return sorted(found, key=lambda n: (first.index(n) if n in first else 2, -int(n)))

    def held(self):
        """{sha256: a file with it} of the releases that are here, as DeltaPatcher's notes on them say; it looks again before it uses one."""
        out = {}
        for n in self.there():
            base = os.path.join(self.home, n)
            try:
                with open(os.path.join(base, '.deltapatcher', 'state.json'), 'r', encoding='utf-8') as f:
                    files = json.load(f)['files']
                for path, (size, sha) in files.items():
                    full = os.path.join(base, *path.split('/'))
                    if path_problem(path) is None and sha not in out and not is_link(full) and os.path.isfile(full) and \
                            os.path.getsize(full) == size:
                        out[sha] = full
            except (OSError, ValueError, KeyError, TypeError, AttributeError, RecursionError):
                continue
        return out

    def building(self):
        return os.path.join(self.dir, '%d-%d' % (self.mod, self.version))

    def to_fetch(self):
        """The bytes the download takes: what no release here has, less what a cut download of it brought."""
        held, cache, left = self.held(), os.path.join(self.building(), '.deltapatcher', 'cache'), 0
        for sha, size in self.man.blobs().items():
            if sha in held:
                continue
            here = 0
            for name in (sha, sha + '.part'):
                try:
                    here = max(here, os.path.getsize(os.path.join(cache, name)))
                except OSError:
                    pass
            left += max(0, size - here)
        return left

    # -- the download

    def begin(self, base):
        """base has nothing the release does not list; what an earlier release has of it is there as a hard link, or as a copy where the
        disk knows none. DeltaPatcher looks at every file, and puts a changed one in place of the link: it never writes into one."""
        real_dir(base, make=True)
        for root, folders, names in os.walk(base):
            rel = os.path.relpath(root, base).replace(os.sep, '/') + '/'
            rel = '' if rel == './' else rel
            if any(is_link(os.path.join(root, n)) for n in folders):
                raise Refused('A link is where the mod is being put together.')
            if not rel and '.deltapatcher' in folders:
                folders.remove('.deltapatcher')
            for n in names:
                if rel + n not in self.man.files or is_link(os.path.join(root, n)):
                    again(os.remove, os.path.join(root, n))
        held = self.held()
        for path, e in self.man.files.items():
            to = os.path.join(base, *path.split('/'))
            if e.sha256 not in held or os.path.lexists(to):
                continue
            os.makedirs(os.path.dirname(to), exist_ok=True)
            try:
                os.link(held[e.sha256], to)
            except OSError:
                shutil.copy2(held[e.sha256], to)

    def exact(self, base):
        """The folder holds the release's files and nothing else. Refused when one is a program or an archive under another name."""
        found = set()
        for root, folders, names in os.walk(base):
            if root == base and '.deltapatcher' in folders:
                folders.remove('.deltapatcher')
            if any(is_link(os.path.join(root, n)) for n in folders):
                return False
            for n in names:
                full = os.path.join(root, n)
                rel = os.path.relpath(full, base).replace(os.sep, '/')
                if rel not in self.man.files or is_link(full) or os.path.getsize(full) != self.man.files[rel].size:
                    return False
                with open(full, 'rb') as f:
                    if f.read(8).startswith(_NOT_CONTENT):
                        raise Refused('This mod is refused. %s: what is in it is not what its name says.' % rel)
                found.add(rel)
        return found == set(self.man.files)

    def progress(self, done, total, label):
        if label != 'downloading' or time.monotonic() - self.told_at < 0.25:
            return
        try:
            self.tell('fetching', percent=str(min(99, 100 * done // total) if total else 0))
        except OSError:
            pass  # the next one says it

    def update(self, folder, watch, check_only=False):
        client = deltapatcher()[0]
        from deltapatcher import filecheck  # what is in the files, before one is in place; ClamAV looks too where this PC has it
        return client.update(self.store, folder, source=make_source(self.store, self.raw, self.sig), trust_key=self.key, check_only=check_only,
                             progress=self.progress, log=self.log, cancel=watch.cancel, check=None if check_only else filecheck.Check('auto'))

    def install(self):
        client, _manifest, _signing, source = deltapatcher()
        watch = Watch(os.path.join(self.dir, 'stop'), self.pid)
        target, base = os.path.join(self.home, str(self.version)), self.building()
        try:
            with client.Lock(self.dir):
                for n in os.listdir(self.dir):
                    if re.fullmatch(r'\d+-\d+', n) and n != os.path.basename(base):
                        drop_tree(os.path.join(self.dir, n))
                if self.whole_already(target, watch):
                    self.tell('placing')
                elif self.version in self.in_use and os.path.lexists(target):
                    raise Refused('This release is in use. Restart the game, then try again.')
                else:
                    self.tell('fetching', percent='0')
                    self.begin(base)
                    self.update(base, watch)
                    if not self.exact(base):
                        raise Refused('The files did not arrive as the author released them.')
                    self.tell('placing')
                    self.place(base, target)
                self.write_down()
        except (client.UpdateError, source.SourceError) as e:
            self.log(e)
            if watch.cancel.is_set() and 'stopped' in str(e):
                return self.tell('stopped')
            raise Refused(say(e))
        except OSError as e:
            self.log(e)
            raise Refused('A file could not be written: %s.' % (e.strerror or e))
        finally:
            watch.cancel.set()
        self.tell('done', percent='100')

    def whole_already(self, target, watch):
        """The release is on the disk already (going back to the one before): looked at file by file, nothing fetched."""
        if self.release(self.version).get('manifest') != self.sha or is_link(target) or not os.path.isdir(target):
            return False
        try:
            return self.update(target, watch, check_only=True).empty() and self.exact(target)
        except deltapatcher()[0].UpdateError as e:
            self.log(e)
            return False

    def place(self, base, target):
        # what an update keeps for undoing it is not needed: the release before this one stays in its own folder
        for n in ('rollback', 'rollback.new', 'cache', 'parts'):
            drop_tree(os.path.join(base, '.deltapatcher', n))
        real_dir(self.home, make=True)
        if not drop_tree(target):
            raise Refused('The old folder of this release is in use. Restart the game, then try again.')
        again(os.rename, base, target)

    def write_down(self):
        """The release is in its folder; record.txt, written last, puts it in use."""
        old = self.record()
        had = whole(old.get('version'))
        before = whole(old.get('before')) if had == self.version else had
        self.known.raise_to('author', self.mod, self.serial)
        self.known.raise_to('newest', self.mod, self.when)
        self.known.save()
        write_whole(os.path.join(self.home, '%d.txt' % self.version),
                    ('label %s\npublished %d\nmanifest %s\ngame %s\n' % (self.man.version, self.when, self.sha, self.fits)).encode('ascii'))
        if self.preview:
            write_whole(os.path.join(self.home, 'preview.png'), self.preview)
        # after going back the player is asked again, or the mod would be carried forward at once
        by_itself = old.get('auto') == '1' and not self.older
        write_whole(os.path.join(self.home, 'record.txt'),
                    ('id %d\nversion %d\nbefore %d\nauto %d\nname %s\nmaker %s\nfrom %s\n'
                     % (self.mod, self.version, before, by_itself, self.title, self.maker or old.get('maker', ''), self.host)).encode('ascii'))
        for n in self.there():
            if int(n) not in (self.version, before) and int(n) not in self.in_use and drop_tree(os.path.join(self.home, n)):
                try:
                    os.remove(os.path.join(self.home, n + '.txt'))
                except OSError:
                    pass


def say(e):
    """DeltaPatcher's reason, for the player."""
    text = str(e)
    bad = re.search(r'refused, and nothing was changed: (.+?)\. Tell its publisher\.', text)
    if bad:
        return game_text('This mod is refused, and nothing was changed. ' + bad.group(1), 180).rstrip('.') + '. Tell its author.'
    for sign, words in (('free space', 'There is not enough free space on the disk.'),
                        ('does not match its SHA-256', 'The author\'s host sent other files than the author released. Nothing was changed.'),
                        ('longer than the manifest', 'The author\'s host sent other files than the author released. Nothing was changed.'),
                        ('answered 404', 'The author\'s host does not have the files any more.'),
                        ('answered 410', 'The author\'s host does not have the files any more.'),
                        ('answered 40', 'The author\'s host refused the download.'),
                        (' failed: ', 'The author\'s host did not answer, or the connection broke off. Try again later.'),
                        ('another update or rollback', 'Another copy of the game is fetching a mod. Try again later.')):
        if sign in text:
            return words
    return game_text(text[:1].upper() + text[1:], 180).rstrip('.') + '.'


def run(game, what, mod, version, in_use=(), pid=0):
    """--mods check, install or removed (which has no mod and no version). 0: state.txt says how it went, well or not."""
    try:
        job = Job(game, mod, version, in_use, pid)
        job.tell('checking')
    except (Refused, OSError) as e:
        print('mods: %s' % e)
        return 1
    try:
        if what == 'removed':
            job.removed()
            job.tell('done')
        else:
            job.check()
            job.tell('ask') if what == 'check' else job.install()
    except Refused as e:
        job.tell('failed', why=e)
    except Exception as e:  # the game has to hear of it, whatever it is
        import traceback
        job.log(traceback.format_exc())
        job.tell('failed', why='Something went wrong (%s).' % type(e).__name__)
    try:
        write_whole(os.path.join(job.dir, 'log.txt'), ('\n'.join(job.log_lines)[-200000:] + '\n').encode('ascii', 'replace'))
    except (OSError, Refused):
        pass
    return 0
