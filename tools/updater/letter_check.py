#!/usr/bin/env python3
"""
letter_check.py -- is a delivery that changes the game a version of its own? deploy-vps.ps1 asks this before it touches the host.

    py -3 tools/updater/letter_check.py <new manifest.json> <live manifest.json>

Players and the Discord bot tell deliveries apart by the build and the letter of its patch (1.75, 1.75b; tools/patch-letter.mjs). A delivery with
other game files under the version that is live already would go out unannounced and without patch notes of its own, so:

    exit 0   the version is newer, or no game file changed
    exit 3   game files changed and the version is the live one, or an older one
    exit 4   as 3, and ts/h9_shadow.txt is the live one too: a server with h9_require_release 3 could not tell the two apart
             (node tools/patch-letter.mjs --shadow)
    exit 2   a manifest cannot be read

What changes without anybody changing the game does not count: IGNORED below.
"""
import json
import re
import sys

IGNORED = re.compile(r'^CHANGELOG\.txt$'          # written from git at every stage
                     r'|\.patch$'                 # the notes about what was changed in a binary
                     r'|^rcbot/(.*\.rld|bot_users\.ini)$'  # what the bots learned in the folder it was staged from
                     r'|^ts/h9_(patch|shadow)\.txt$', re.I)  # the version itself
SHADOW = 'ts/h9_shadow.txt'


def version_of(manifest):
    """((1, 75), 'b') of 1.75b; ValueError when the manifest names no build."""
    build = str(manifest.get('build') or '')
    if not re.fullmatch(r'\d{1,3}(\.\d{1,3}){1,2}', build):
        raise ValueError('it names no build')
    letter = manifest.get('patch')
    numbers = [int(n) for n in build.split('.')]
    return tuple(numbers + [0] * (3 - len(numbers))), letter if isinstance(letter, str) and re.fullmatch('[a-z]', letter) else ''


def name_of(manifest):
    return str(manifest['build']) + version_of(manifest)[1]


def changed_files(new, live):
    def hashes(manifest):
        return {e['path']: e['sha256'] for key in ('files', 'seeds') for e in manifest.get(key) or [] if not IGNORED.search(e['path'])}
    a, b = hashes(new), hashes(live)
    return sorted(p for p in a.keys() | b.keys() if a.get(p) != b.get(p))


def shadow_of(manifest):
    return next((e['sha256'] for e in manifest.get('files') or [] if e['path'].lower() == SHADOW), None)


def judge(new, live):
    """(exit code, what to say)"""
    changed = changed_files(new, live)
    was, now = name_of(live), name_of(new)
    if version_of(new) > version_of(live):
        return 0, '%s is live, this is %s: %d game file(s) differ' % (was, now, len(changed))
    if not changed:
        return 0, '%s is live and no game file differs: no new letter needed' % was
    shown = ''.join('\n    ' + p for p in changed[:8]) + ('\n    ... and %d more' % (len(changed) - 8) if len(changed) > 8 else '')
    if version_of(new) < version_of(live):
        return 3, '%s is live and this is %s, an OLDER version: %d game file(s) differ%s' % (was, now, len(changed), shown)
    if shadow_of(new) is None or shadow_of(new) == shadow_of(live):
        return 4, '%s is live already, %d game file(s) differ and the number in %s was not raised%s' % (was, len(changed), SHADOW, shown)
    return 3, '%s is live already and this is %s too, but %d game file(s) differ%s' % (was, now, len(changed), shown)


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip())
        return 2
    manifests = []
    for path in argv:
        try:
            with open(path, 'r', encoding='utf-8') as f:
                manifests.append(json.load(f))
            version_of(manifests[-1])
            changed_files(manifests[-1], manifests[-1])
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as e:
            print('%s cannot be read: %s' % (path, e))
            return 2
    code, text = judge(*manifests)
    print(text)
    return code


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
