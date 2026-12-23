# Builds and compares tests\rallymenu_test.cpp: the rally menus of an older commit, of this tree with cl_h9_arp_ui 0, and with 1.
#   python rallymenu_test.py <emscripten folder> <freevgui folder> <fonts folder> <work folder> [commit]
# The commit is one from before the new look. Nothing is shown and nothing but the work folder is written to.
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
CL = os.path.dirname(HERE)
RETS = os.path.dirname(CL)
NOWIN = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
EM, FV, FONTS, WORK = [os.path.abspath(a) for a in sys.argv[1:5]]
OLD = sys.argv[5] if len(sys.argv) > 5 else 'HEAD'
SDK = os.path.dirname(os.path.dirname(EM))
WRAP = '_ZN5cmdui2Ui4TextEffPKcifNS_3RgbEiifbbf'


def run(cmd, **k):
    return subprocess.run(cmd, capture_output=True, creationflags=NOWIN, **k)


def tool(kind):
    root = os.path.join(SDK, kind)
    exe = 'python.exe' if kind == 'python' else 'node.exe'
    for d in sorted(os.listdir(root)):
        for p in (os.path.join(root, d, exe), os.path.join(root, d, 'bin', exe)):
            if os.path.exists(p):
                return p
    raise SystemExit('no %s under %s' % (exe, root))


def em(args):
    env = dict(os.environ, EM_CONFIG=os.path.join(SDK, '.emscripten'), EM_CACHE=os.path.join(WORK, 'cache'))
    r = run([tool('python'), os.path.join(EM, 'em++.py')] + args, env=env, cwd=WORK)
    if r.returncode:
        raise SystemExit((r.stdout + r.stderr).decode('latin1')[-6000:])


def cc(src, obj, flags):
    obj = os.path.join(WORK, obj)
    if not os.path.exists(obj) or os.path.getmtime(obj) < os.path.getmtime(src) or 'h9' in os.path.basename(obj):
        em(['-c', '-O1', '-w', '-fno-strict-aliasing', '-o', obj, src] + flags)
    return obj


INC = ['-I' + p for p in [CL + '/hl', CL, CL + '/particleman'] + [RETS + '/' + d for d in ('dlls', 'common', 'game_shared', 'public', 'pm_shared', 'engine', 'utils/vgui/include')]]
CLIENT = ['-std=gnu++17', '-fpermissive', '-DCLIENT_DLL', '-DCLIENT_WEAPONS', '-DGNUC', '-DHL_DLL', '-DLINUX', '-DPOSIX', '-D_LINUX', '-D_POSIX', '-DUNIFIED_SDK_CONFIG="t"', '-I' + WORK] + INC


def main():
    os.makedirs(WORK, exist_ok=True)
    old = os.path.join(WORK, 'old')
    os.makedirs(old, exist_ok=True)
    text = run(['git', 'show', OLD + ':reTS/cl_dll/vgui_H9RallyMenu.cpp'], cwd=HERE).stdout
    open(os.path.join(old, 'vgui_H9RallyMenu.cpp'), 'wb').write(text)
    open(os.path.join(WORK, 'UnifiedSDKConfig.h'), 'a').close()
    lib = []
    fv = [os.path.join(d, f) for d in (FV, FV + '/controls', FV + '/platform/common') for f in sorted(os.listdir(d)) if f.endswith('.cpp')]
    for s in fv + [FV + '/platform/posix/app.cpp', FV + '/platform/posix/font.cpp']:
        name = 'fv_' + os.path.relpath(s, FV).replace(os.sep, '_').replace('/', '_') + '.o'
        lib.append(cc(s, name, ['-std=gnu++17', '-DFREEVGUI_NO_GLOBAL_NEW', '-I' + FV]))
    # the hud is a zeroed block: the menus read its screen size and time
    hud = os.path.join(WORK, 'hud.c')
    open(hud, 'w').write('_Alignas(16) char gHUD[1 << 22];\n')
    em(['-x', 'c', '-c', hud, '-o', os.path.join(WORK, 'hud.o')])
    lib += [os.path.join(WORK, 'hud.o'), cc(CL + '/vgui_CustomObjects.cpp', 'custom.o', CLIENT), cc(CL + '/h9_cmdui.cpp', 'h9_cmdui.o', CLIENT)]
    test = HERE + '/rallymenu_test.cpp'
    logs = {}
    for name, src, extra in (('old', old + '/vgui_H9RallyMenu.cpp', []), ('new', CL + '/vgui_H9RallyMenu.cpp', ['-DH9_NEWLOOK'])):
        obj = cc(test, 'h9_test_%s.o' % name, CLIENT + extra + ['-DRALLY_SRC="%s"' % src.replace('\\', '/')])
        em(['-O1', '-o', os.path.join(WORK, name + '.cjs'), obj] + lib + ['-sNODERAWFS=1', '-sALLOW_MEMORY_GROWTH=1', '-sEXIT_RUNTIME=1', '-sSTACK_SIZE=1048576', '-sERROR_ON_UNDEFINED_SYMBOLS=0', '-Wl,--wrap=' + WRAP])
    bad = 0
    for w, h in ((1920, 1080), (1024, 768), (640, 480), (2560, 1080)):
        for name, build, look in (('before', 'old', 0), ('look0', 'new', 0), ('look1', 'new', 1)):
            pics = os.path.join(WORK, 'pics')
            os.makedirs(pics, exist_ok=True)
            r = run([tool('node'), os.path.join(WORK, build + '.cjs'), str(look), FONTS, str(w), str(h)] + ([pics] if look and w == 1920 else []), cwd=WORK)
            out = r.stdout.decode('latin1')
            open(os.path.join(WORK, '%s_%d.txt' % (name, w)), 'w', encoding='latin1').write(out)
            faults = [l for l in out.split('\n') if re.match(r'NOT DRAWN|NO BUTTON|DRAWN', l)]
            if r.returncode or 'faults 0' not in out:
                print(w, h, name, 'FAILED', r.returncode, r.stderr.decode('latin1')[-1500:], '\n'.join(faults[:12]))
                bad += 1
            logs[name] = out.split('\n')
        same = logs['before'] == logs['look0']
        plain = lambda l: [x for x in l if x[:1] not in '^~' or not x]
        a, b = plain(logs['before']), plain(logs['look1'])
        n = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), None)
        ok = a == b
        clicks = sum(l.startswith('click on') for l in a)
        keys = sum(l.startswith('  key ') for l in a)
        states = sum(l.startswith('== ') for l in a)
        print('%dx%d: %d states, %d clicks, %d keys, %d lines drawn. cl_h9_arp_ui 0 as before: %s; 1 the same but for the drawing: %s' % (w, h, states, clicks, keys, sum(l.startswith('^') for l in logs['before']), same, ok))
        if not same:
            i = next((i for i, (p, q) in enumerate(zip(logs['before'], logs['look0'])) if p != q), 0)
            print('  first other line', i, repr(logs['before'][i:i + 2]), repr(logs['look0'][i:i + 2]))
        if not ok:
            print('  first other line', n, repr(a[n:n + 2] if n is not None else len(a)), repr(b[n:n + 2] if n is not None else len(b)))
        bad += (not same) + (not ok) + (not states)
    print('rallymenu_test:', 'FAILED' if bad else 'ok')
    return 1 if bad else 0


sys.exit(main())
