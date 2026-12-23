# test_studiocache.py <engine tree with the patch applied> [models folder]: see boxes_test.c. Needs Visual Studio's Build Tools; starts no program of its own.
import subprocess,ctypes as c,glob,os,shutil,struct,sys,tempfile
D=os.path.dirname(os.path.abspath(__file__)); E=os.path.abspath(sys.argv[1]); M=sys.argv[2] if len(sys.argv)>2 else os.path.join(D,'../../../H9XASH/ts/models')
O=tempfile.mkdtemp(prefix='h9box'); X=os.environ.get('H9_DEPS',os.path.join(D,'../../deps'))
inc=[r'engine\server',r'engine\client','engine',r'engine\common',r'engine\platform','filesystem','public','common','pm_shared',r'3rdparty\library_suffix\include',r'3rdparty\mbedtls',r'3rdparty\mbedtls\mbedtls\include',r'3rdparty\mbedtls\mbedtls\tf-psa-crypto\include']
defs='XASH_GAMEDIR=\\"valve\\" XASH_LOW_MEMORY=0 ENGINE_DLL=1 _CRT_SILENCE_NONCONFORMING_TGMATH_H=1 ALLOCA_H=^<malloc.h^> HAVE_TGMATH_H=1 HAVE_STRNICMP=1 HAVE_STRICMP=1 XASH_SDL=2'.split()
bat='@echo off\ncall "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul 2>nul\ncd /d "%s"\ncl /nologo /O2 /MT /LD /w /we4013 %s %s /I"%s" /I"%s" /Fe:t.dll "%s" "%s" "%s" /link /FORCE:UNRESOLVED\n'%(
  O,' '.join('/D'+d for d in defs),' '.join('/I"%s"'%os.path.join(E,i) for i in inc),os.path.join(X,r'SDL2-2.32.10\include'),os.path.join(X,r'SDL2-2.32.10\include\SDL2'),
  os.path.join(O,'all.c'),os.path.join(E,r'public\xash3d_mathlib.c'),os.path.join(E,r'public\matrixlib.c'))
open(os.path.join(O,'all.c'),'w').write('#include "%s"\n#include "%s"\n'%(os.path.join(E,'engine/common/mod_studio.c').replace('\\','/'),os.path.join(D,'boxes_test.c').replace('\\','/')))
open(os.path.join(O,'b.bat'),'w').write(bat)
r=subprocess.run(['cmd','/d','/c',os.path.join(O,'b.bat')],capture_output=True,text=True,creationflags=0x08000000)
if not os.path.exists(os.path.join(O,'t.dll')): sys.exit(r.stdout[-3000:]+r.stderr[-500:])
L=c.CDLL(os.path.join(O,'t.dll')); L.timing.restype=c.c_double; L.model.argtypes=[c.c_int,c.c_void_p]; L.timing.argtypes=[c.c_int,c.c_int,c.c_int,c.c_float]
keep=[]; seqs=0
for f in sorted(glob.glob(M+'/**/*.mdl',recursive=True)):
    b=open(f,'rb').read()
    if len(b)<244 or struct.unpack_from('<4si',b)!=(b'IDST',10): continue
    boxes,nseq=struct.unpack_from('<i',b,156)[0],struct.unpack_from('<i',b,164)[0]
    if not boxes or not nseq or len(keep)>=2048: continue
    buf=c.create_string_buffer(b,len(b)); keep.append(buf); seqs+=nseq; L.model(len(keep)-1,c.addressof(buf))
print(len(keep),'models with boxes,',seqs,'sequences')
bad=0
for crowd,asks,seed in ((6,20000,1),(38,200000,2),(128,200000,3),(700,300000,4),(3000,300000,5)):
    L.clear(); w=c.c_int(); s=c.c_float(); n=L.run(len(keep),crowd,asks,seed,c.byref(w),c.byref(s)); bad+=n
    print(f'{crowd} men, {asks} asked: {w.value} worked out, {int(s.value)} boxes, {n} wrong')
for crowd in (6,38,64,128): print(f'{crowd} men who stand, microseconds a look: none %.2f, old store %.2f, new %.2f'%tuple(L.timing(len(keep),crowd,60000,v) for v in (-1,0,1)))
h=L._handle; del L; c.windll.kernel32.FreeLibrary(c.c_void_p(h)); shutil.rmtree(O,ignore_errors=True)
print('FAILED' if bad else 'all the same'); sys.exit(bad!=0)
