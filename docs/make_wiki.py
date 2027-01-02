#!/usr/bin/env python3
"""make_wiki.py -- builds a complete GitHub wiki, from scratch, out of the docs in this folder.

    python docs\\make_wiki.py --out D:\\temp\\wiki                       write the wiki's pages into a folder
    python docs\\make_wiki.py --out <clone of the .wiki repo> --clean     the same, removing the pages it finds there first
    python docs\\make_wiki.py --check                                    convert everything, write nothing, report broken links

Docs in the subfolders named in SUBDIRS (docs\\strategy) become pages too, and the Strategy mode topic of Home lists STRATEGY*.
Every .txt and .md in docs\\ becomes a page named after its file (ARP_GATE.txt is the page ARP_GATE), and so do the repository's
README.txt and CVARS.md. Home.md lists them by topic, _Sidebar.md is that list beside every page, and _Footer.md says where the
pages come from. A plain-text doc is turned into Markdown as it is written in this folder:

  - a line underlined with ===== or ----- is a heading;
  - " * " starts a point of a list, and the lines indented under it go on with it;
  - other lines run together into paragraphs;
  - indented blocks and lines with columns lined up by spaces (tables, commands, file trees) stay exactly as they are, in a box
    of fixed-width text;
  - "[[ words ]]" on a line of its own begins a part that the page shows closed, with these words to click on; "[[ end ]]" ends it;
  - docs\\NAME.txt, docs/NAME.txt and NAME.txt, for a doc that has a page, become links to that page.

Nothing is sent anywhere: the script only writes files. To put the wiki on GitHub (once):
  1. On github.com, the repository's Wiki tab: create the first page (any text). That makes the wiki's own repository.
  2. Clone it: https://github.com/<owner>/<repo>.wiki.git (GitHub Desktop: File, Clone repository, URL).
  3. python docs\\make_wiki.py --out <that clone> --clean
  4. Commit and push it in GitHub Desktop.
Run steps 3 and 4 again whenever the docs change. Edit the docs in the repository, never the wiki: the next run replaces it.
Python 3 standard library only. ASCII in, ASCII out (anything else is written as it is read, UTF-8)."""

import argparse
import datetime
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..'))

# Files of docs\ that are no page: copies, examples and data, and MODS_SITE (for whoever runs havoc9.org)
SKIP = re.compile(r'(\.orig|\.bak|\.csv|_example)$|^make_wiki\.py$|^MODS_SITE\.txt$', re.I)
# The repository's own docs that become pages too
ROOT_PAGES = ['README.txt', 'CVARS.md']
# Folders of docs\ whose docs become pages too, named after their files (docs\strategy\STRATEGY_OVERVIEW.txt is the page STRATEGY_OVERVIEW),
# so a file name in them must be unique across docs\ and its subfolders
SUBDIRS = ['strategy']

# The topics of Home and the sidebar, in order: the first rule a page's name matches puts it there
TOPICS = [
    ('Playing and commands', r'^(COMMANDS|CVARS|GAME_MODES|CLASSES|ASSAULT|CAPTURE_THE_FLAG|DUEL|WEAPON_DAMAGES|LOADOUT_REWORK|RADIO|'
                             r'TEXT_TO_SPEECH|WEATHER|CHAT_BUBBLES|FIRST_PERSON|CONTEXT_ANIMATIONS|INTRO_VIDEO|CUSTOM_.*|'
                             r'H9_VGUI|BOT_OBJECTIVES|PLAYER_LIMIT_128|NEW_RENDERER|RAGDOLLS)$'),
    ('Strategy mode', r'^STRATEGY(_.*)?$'),
    ('Apollo RP (roleplay)', r'^(APOLLO_RP|ARP_.*|LEGACY_ROLEPLAY|CENTRAL_DEV_KEY|SPACEDOCK_MEASUREMENTS)$'),
    ('Adventure (msscript)', r'^(MSSCRIPT.*|MS_.*|IMPLANTS|SMART_WEAPONS)$'),
    ('Online, havoc9.org and hosting', r'^(H9_PRESENCE|RICH_PRESENCE|H9_COMMUNITIES|H9_COMPETITIVE|H9_MOTD|HTTP_SERVER_MOTD|H9WEB_.*|'
                                       r'WEBSITE|GOLDMINE|NETWORKING|P2P_.*|NODEMOD_.*|PRIVACY_NOTES|SERVER_CUSTOM|HAVOC9_SETUP|DEPLOY_.*|DOCKER)$'),
    ('Maps, models and content', r'^(MAP_ENTITIES|MODEL_GENERATOR|CHARACTER_FROM_PICTURES|ADDING_A_WEAPON|LOADING_PICTURES|AMX_PRESETS|AUDIO_FORMAT_NOTES|'
                                 r'MODS_.*|FFMPEG_ADDITIONS|FLOATED_PRECACHES|XASH_MAPPING_LIMITATIONS|HD_TEXTURES|H9_UPSCALE|SMAK_.*)$'),
    ('Building, releases and tools', r'^(README|BUILDING|TOOLS|LINUX_.*|GIT_LFS|ADD_AN_.*|PATCH_.*|AGENT_.*|TESTFLOW|STATUS_CHECK|'
                                     r'H9_RELEASE|SHIP_A_VERSION|RELEASE_NOTES|ENGINE_DIFFERENTIALS)$'),
]
OTHER = 'Everything else'
# Topics whose pages have a reading order: these first, the rest after them by name
FIRST = {
    'Strategy mode': ['STRATEGY_OVERVIEW', 'STRATEGY_PLAYER', 'STRATEGY_CONTROLS', 'STRATEGY_COMMANDER', 'STRATEGY_BUILDINGS', 'STRATEGY_VEHICLES',
                      'STRATEGY_RESEARCH', 'STRATEGY_ADMIN', 'STRATEGY_CUSTOMIZING', 'STRATEGY_MAPPING', 'STRATEGY_VEHICLE_MODELS', 'STRATEGY'],
}


def page_name(file_name):
    return os.path.splitext(os.path.basename(file_name))[0]


def topic_of(name):
    for title, rule in TOPICS:
        if re.match(rule, name, re.I):
            return title
    return OTHER


def sources():
    """(page name, path) of every doc that becomes a page, docs\\ first, then the repository's own."""
    out = []
    for name in sorted(os.listdir(HERE), key=str.lower):
        path = os.path.join(HERE, name)
        if not os.path.isfile(path) or SKIP.search(name) or not name.lower().endswith(('.txt', '.md')):
            continue
        out.append((page_name(name), path))
    for sub in SUBDIRS:
        folder = os.path.join(HERE, sub)
        for name in sorted(os.listdir(folder), key=str.lower) if os.path.isdir(folder) else []:
            path = os.path.join(folder, name)
            if os.path.isfile(path) and not SKIP.search(name) and name.lower().endswith(('.txt', '.md')) \
                    and page_name(name) not in [p for p, _ in out]:
                out.append((page_name(name), path))
    for name in ROOT_PAGES:
        path = os.path.join(ROOT, name)
        if os.path.isfile(path) and page_name(name) not in [p for p, _ in out]:
            out.append((page_name(name), path))
    return out


def read(path):
    with open(path, 'rb') as f:
        data = f.read()
    try:
        text = data.decode('utf-8')
    except UnicodeDecodeError:
        text = data.decode('latin-1')
    return text.replace('\r\n', '\n').replace('\r', '\n').replace('\t', '    ')


# ---- links

def link_re(pages):
    names = sorted(pages, key=len, reverse=True)
    if not names:
        return None
    alt = '|'.join(re.escape(n) for n in names)
    # docs\NAME.txt, docs/NAME.txt, NAME.txt, NAME.md: a page's file, as the docs name each other
    return re.compile(r'(?<![\w/\\.])(?:docs[\\/])?(' + alt + r')\.(?:txt|md)\b')


def add_links(text, rx, me, found):
    if rx is None:
        return text

    def one(m):
        name = m.group(1)
        found.add(name)
        return m.group(0) if name == me else '[%s](%s)' % (m.group(0).replace('\\', '\\\\'), name)
    return rx.sub(one, text)


def plain(text):
    """The same words in Markdown: a \\ stays one also before a sign (ts_mods\\local\\<name>), and < is no HTML."""
    return text.replace('\\', '\\\\').replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def prose(text, rx, me, found):
    """Plain words for Markdown, with the names of other docs as links. What stands between ` ` is shown as it is."""
    kept = []

    def keep(made):
        kept.append(made)
        return '\0%d\0' % (len(kept) - 1)
    text = re.sub(r'`[^`\n]+`', lambda m: keep(m.group(0)), text)
    if rx is not None:
        text = rx.sub(lambda m: m.group(0) if m.group(1) == me else keep(add_links(m.group(0), rx, me, found)), text)
    text = escaped(text)
    return re.sub('\0(\\d+)\0', lambda m: kept[int(m.group(1))], text)


def escaped(text):
    text = plain(text)
    text = re.sub(r'^(\s*)([#>+])', lambda m: m.group(1) + '\\' + m.group(2), text)
    text = re.sub(r'^(\s*)(\d+)\. ', r'\1\2\\. ', text)
    text = text.replace('*', '\\*').replace('_', '\\_') if re.search(r'(^|\s)[*_]\S|\S[*_](\s|$)', text) else text
    return text


# ---- the conversion of a plain-text doc

UNDER = re.compile(r'^\s*(=+|-+)\s*$')
BULLET = re.compile(r'^(\s{0,3})([*-]|\d+\.)( {1,2})(\S.*)$')
FOLD = re.compile(r'^\[\[ (.+) \]\]$')
COLUMNS = re.compile(r'\S {3,}\S')


def tablelike(line):
    return bool(COLUMNS.search(line.strip())) or line.startswith('    ')


def framed(lines, i):
    """Where the frame that opens at line i closes: a line of = or -, a few lines of text, the same line again. Else None."""
    rule = lines[i].rstrip()
    if not UNDER.match(rule) or rule.startswith('    ') or len(rule.strip()) < 10:
        return None
    for j in range(i + 1, min(i + 16, len(lines))):
        s = lines[j].rstrip()
        if UNDER.match(s) and not s.startswith('    ') and len(s.strip()) >= 10:
            return j if s.strip()[0] == rule.strip()[0] and lines[i + 1].strip() and j > i + 1 else None
        if not s and rule.strip()[0] == '-':
            return None
    return None


def convert_txt(text, me, rx, found):
    lines = text.split('\n')
    closes = set()     # the lines that close a framed heading
    out = []
    para = []          # the lines of the paragraph or the list point being read
    para_kind = None   # 'p' or the list marker's indent as text
    mark = ['-']       # the point's own mark: - or its number
    block = []         # the lines of a fixed-width box
    boxed_point = [False]  # is the box being read under a point of a list?
    first_heading = [True]

    def flush_para():
        if para:
            words = ' '.join(s.strip() for s in para)
            body = prose(words, rx, me, found)
            if para_kind == 'p' and out and out[-1] is None:
                out[-1] = ''       # else the words would go on with the list's last point
            out.append((mark[0] + ' ' + body) if para_kind != 'p' else body)
            out.append('' if para_kind == 'p' else None)
            para.clear()

    def flush_block():
        if block:
            while block and not block[-1].strip():
                block.pop()
            if block:
                if out and out[-1] is None:
                    out[-1] = ''
                out.append('```text')
                out.extend(b.replace('```', "'''") for b in block)
                out.append('```')
                out.append('')
            block.clear()

    i = 0
    while i < len(lines):
        line = lines[i].rstrip()
        nxt = lines[i + 1].rstrip() if i + 1 < len(lines) else ''

        # a part that is shown closed
        m = FOLD.match(line)
        if m:
            flush_para()
            flush_block()
            if out and out[-1] is None:
                out[-1] = ''
            out.extend(['</details>', ''] if m.group(1) == 'end' else ['<details>', '<summary><b>%s</b></summary>' % plain(m.group(1)), ''])
            i += 1
            continue

        # a heading in a frame, and a line that only divides
        if UNDER.match(line) and len(line.strip()) >= 10 and (not line.startswith(' ') or i in closes or (not block and not line.startswith('    '))):
            flush_para()
            flush_block()
            if out and out[-1] is None:
                out[-1] = ''
            end = None if i in closes else framed(lines, i)
            if end:
                closes.add(end)
                out.append(('# ' if first_heading[0] else '## ') + plain(lines[i + 1].strip()))
                out.append('')
                first_heading[0] = False
                i += 2
                continue
            if i not in closes and out:
                out.append('---')
                out.append('')
            i += 1
            continue

        # a heading: a line, and a line of = or - under it
        if line.strip() and UNDER.match(nxt) and len(nxt.strip()) >= 3 and i + 1 not in closes \
                and (not line.startswith(' ') or (not block and not line.startswith('    ')
                                                  and (not tablelike(line) or re.match(r' *\d+\w?\. ', line)))):
            flush_para()
            flush_block()
            if out and out[-1] is None:
                out[-1] = ''
            level = '#' if first_heading[0] and nxt.strip().startswith('=') else '##'
            first_heading[0] = False
            heading = plain(line.strip())
            out.append('%s %s' % (level, heading))
            out.append('')
            i += 2
            continue

        if not line.strip():
            flush_para()
            # a blank line inside a box stays when the box goes on after it
            if block and i + 1 < len(lines) and lines[i + 1].startswith('  ') and lines[i + 1].strip():
                block.append('')
            else:
                flush_block()
            i += 1
            continue

        m = BULLET.match(line)
        # a point ends a box that stood under the point before it (the box is indented more than the point is)
        if m and not tablelike(m.group(4)) and (not block or (boxed_point[0] and len(m.group(1)) < len(block[0]) - len(block[0].lstrip()))):
            flush_para()
            flush_block()
            boxed_point[0] = True
            para_kind = m.group(1) + ' ' * len(m.group(2) + m.group(3))
            mark[0] = m.group(2) if m.group(2)[0].isdigit() else '-'
            para.append(m.group(4))
            i += 1
            continue

        # the lines indented under a point of a list go on with it
        if para and para_kind != 'p' and line.startswith(para_kind) and not line.startswith(para_kind + ' ') \
                and not COLUMNS.search(line.strip()):
            para.append(line)
            i += 1
            continue

        if tablelike(line) or (line.startswith('  ') and not para) or block:
            if not block:
                flush_para()
            if line.startswith('  ') or tablelike(line) or not line.strip():
                block.append(line)
                i += 1
                continue
            flush_block()

        if para and para_kind != 'p':
            flush_para()
        boxed_point[0] = False
        para_kind = 'p'
        para.append(line)
        i += 1

    flush_para()
    flush_block()
    md = '\n'.join(s for s in out if s is not None)
    return re.sub(r'\n{3,}', '\n\n', md).strip() + '\n'


def convert_md(text, me, rx, found):
    """A Markdown doc stays as it is; its links to other docs' files become links to their pages."""
    out, fence = [], False
    for line in text.split('\n'):
        if line.strip().startswith('```'):
            fence = not fence
        out.append(line if fence else add_links(line, rx, me, found))
    return '\n'.join(out).strip() + '\n'


def title_of(text, name):
    for line in text.split('\n'):
        s = line.strip().lstrip('#').strip()
        if s and not UNDER.match(s):
            return s[:100]
    return name


# ---- the wiki

def repo_url():
    try:
        url = subprocess.run(['git', '-C', ROOT, 'remote', 'get-url', 'origin'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                             timeout=10).stdout.decode().strip()
    except (OSError, subprocess.SubprocessError):
        return ''
    url = re.sub(r'\.git$', '', url)
    m = re.match(r'git@github\.com:(.+)$', url)
    return 'https://github.com/' + m.group(1) if m else url


def build(check_only, out_dir, clean):
    docs = sources()
    names = [n for n, _ in docs]
    rx = link_re(names)
    pages, links, titles = {}, {}, {}
    for name, path in docs:
        text = read(path)
        found = set()
        md = convert_md(text, name, rx, found) if path.lower().endswith('.md') else convert_txt(text, name, rx, found)
        titles[name] = title_of(text, name)
        pages[name] = md
        links[name] = found

    by_topic = {}
    for name in names:
        by_topic.setdefault(topic_of(name), []).append(name)
    order = [t for t, _ in TOPICS if t in by_topic] + ([OTHER] if OTHER in by_topic else [])

    today = datetime.date.today().isoformat()
    url = repo_url()
    home = ['# HAVOC 9', '',
            'The documentation of HAVOC 9: The Specialists on H9XASH, its game modes, Apollo RP, the adventures, havoc9.org and how all of '
            'it is built and released. Every page here is made from the repository\'s `docs` folder by `docs/make_wiki.py`.', '']
    side = ['**[Home](Home)**', '']
    for t in order:
        home.append('## ' + t)
        home.append('')
        side.append('**' + t + '**')
        side.append('')
        first = FIRST.get(t, [])
        for name in sorted(by_topic[t], key=lambda n: (first.index(n) if n in first else len(first), n.lower())):
            title = titles[name]
            desc = '' if title.replace('_', ' ').lower() == name.replace('_', ' ').lower() else ': ' + escaped(title)
            home.append('- [%s](%s)%s' % (name, name, desc))
            side.append('- [%s](%s)' % (name, name))
        home.append('')
        side.append('')
    pages['Home'] = '\n'.join(home).strip() + '\n'
    pages['_Sidebar'] = '\n'.join(side).strip() + '\n'
    pages['_Footer'] = ('Made from the docs in %s by docs/make_wiki.py on %s. Edit the docs there, never here: the next run replaces every page.\n'
                        % ('[the repository](%s)' % url if url else 'the repository', today))

    broken = sorted({(n, l) for n, ls in links.items() for l in ls if l not in pages})
    print('%d docs, %d pages with Home, _Sidebar and _Footer, %d topics' % (len(docs), len(pages), len(order)))
    for t in order:
        print('  %-34s %d' % (t, len(by_topic[t])))
    if broken:
        print('links to pages that are not there: %d' % len(broken))
        for n, l in broken:
            print('  %s -> %s' % (n, l))
    if check_only:
        return 1 if broken else 0

    os.makedirs(out_dir, exist_ok=True)
    if clean:
        removed = 0
        for f in os.listdir(out_dir):
            p = os.path.join(out_dir, f)
            if os.path.isfile(p) and f.lower().endswith('.md'):
                os.remove(p)
                removed += 1
        print('removed %d old pages from %s' % (removed, out_dir))
    for name, md in pages.items():
        with open(os.path.join(out_dir, name + '.md'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(md)
    print('wrote %d pages into %s' % (len(pages), out_dir))
    print()
    print('To publish (nothing was sent anywhere):')
    print('  1. github.com: the repository\'s Wiki tab, create the first page once, if the wiki has none yet.')
    print('  2. clone %s.wiki.git (GitHub Desktop: File, Clone repository, URL), if it is not cloned yet.' % (url or 'https://github.com/<owner>/<repo>'))
    print('  3. python docs\\make_wiki.py --out <that clone> --clean')
    print('  4. commit and push the clone in GitHub Desktop.')
    return 0


def main():
    ap = argparse.ArgumentParser(description='Builds a complete GitHub wiki from the docs folder. Writes files only; never pushes.')
    ap.add_argument('--out', help='the folder the pages go into (a clone of <repo>.wiki.git to publish them)')
    ap.add_argument('--clean', action='store_true', help='remove every .md page in --out first (its .git stays): a wiki made from scratch')
    ap.add_argument('--check', action='store_true', help='convert everything, write nothing, report broken links')
    a = ap.parse_args()
    if not a.check and not a.out:
        ap.error('--out <folder> or --check')
    if a.out and os.path.normcase(os.path.abspath(a.out)) in (os.path.normcase(HERE), os.path.normcase(ROOT)):
        ap.error('--out must be a folder of its own, not docs or the repository')
    return build(a.check, a.out, a.clean)


if __name__ == '__main__':
    sys.exit(main())
