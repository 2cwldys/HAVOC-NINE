# test_startcfg.py <engine tree with the patches applied>: Host_ExecConfig (engine-h9-stockcfg.patch) and the say: line's limit,
# h9_chatmax (engine-h9-chatinput.patch), lifted out of the engine's source and run with stand-ins for the rest of it. Needs Visual
# Studio's Build Tools; makes a DLL, starts no program of its own.
import ctypes as c, os, re, shutil, subprocess, sys, tempfile

E = os.path.abspath(sys.argv[1])
H9 = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'overlay', 'ts')


def source(rel):
    return open(os.path.join(E, *rel.split('/')), encoding='latin-1').read().replace('\r\n', '\n')


def lift(text, head):
    at = text.index(head + '\n{')
    return text[at:text.index('\n}\n', at) + 3]


console, host = source('engine/client/console.c'), source('engine/common/host.c')
lifted = [lift(console, h) for h in (
    'static void Con_ClearField( field_t *edit )', 'static void Field_Paste( field_t *edit )', 'static void Field_GoTo( field_t *edit, int pos )',
    'static qboolean Con_ChatFits( const field_t *edit, int len, int ch )', 'static void Field_CharEvent( field_t *edit, int ch )')]
C = r'''
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
typedef int qboolean; typedef unsigned char byte; typedef long fs_offset_t;
#define true 1
#define false 0
#define MAX_STRING 256
#define MAX_TOKEN 2048
#define ARRAYSIZE( p ) ( sizeof( p ) / sizeof( p[0] ))
#define Q_min( a, b ) ((( a ) < ( b )) ? ( a ) : ( b ))
#define Q_max( a, b ) ((( a ) > ( b )) ? ( a ) : ( b ))
#define Q_strlen strlen
#define Q_strcmp strcmp
#define Q_strstr strstr
#define XASH_ENGINE_NAME "Xash3D FWGS"
#define X __declspec( dllexport )
typedef struct { char buffer[MAX_STRING]; int cursor, scroll, widthInChars; } field_t;
static struct { field_t input, chat; } con;
static struct { qboolean key_overstrike, config_executed; } host;
static struct { qboolean accept_utf8; } cls;
static struct { float value; } h9_chatmax;
static char clip[4096];
static char *Sys_GetClipboardData( void ) { return clip; }
static void Field_CharEvent( field_t *edit, int ch );
''' + '\n'.join(lifted) + r'''
// Host_ExecConfig's files and commands
static char *s_config, *s_stock; static char ran[4096];
static char **file_of( const char *n ) { return !strcmp( n, "config.cfg" ) ? &s_config : &s_stock; }
static qboolean FS_FileExists( const char *n, int g ) { return g && *file_of( n ); }
static fs_offset_t FS_FileSize( const char *n, int g ) { return *file_of( n ) ? (long)strlen( *file_of( n )) : -1; }
static byte *FS_LoadFile( const char *n, void *s, int g ) { return *file_of( n ) ? (byte *)_strdup( *file_of( n )) : 0; }
static void Mem_Free( void *p ) { free( p ); }
static void Con_Printf( const char *f, ... ) { }
static void Cbuf_AddText( const char *t ) { strcat( ran, t ); }
static void Cbuf_AddTextf( const char *f, const char *a ) { sprintf( ran + strlen( ran ), f, a ); }
static void Cbuf_Execute( void ) { }
static void Cvar_Set( const char *n, const char *v ) { sprintf( ran + strlen( ran ), "set %s %s\n", n, v ); }
static char *COM_ParseFile( char *d, char *t, int size )
{
	int n = 0;
	for( ;; )
	{
		while( *d && (byte)*d <= ' ' ) d++;
		if( !*d ) return 0;
		if( d[0] == '/' && d[1] == '/' ) { while( *d && *d != '\n' ) d++; continue; }
		break;
	}
	if( *d == '"' ) { d++; while( *d && *d != '"' ) t[n++] = *d++; if( *d ) d++; }
	else while( (byte)*d > ' ' ) t[n++] = *d++;
	t[n] = 0;
	return d;
}
''' + lift(host, 'static void Host_ExecConfig( void )') + r'''
X const char *start( char *config, char *stock ) { s_config = config; s_stock = stock; ran[0] = 0; host.config_executed = false; Host_ExecConfig(); return ran; }
X void open_line( int max, int utf8, int over ) { Con_ClearField( &con.chat ); Con_ClearField( &con.input ); con.chat.widthInChars = con.input.widthInChars = 80;
	h9_chatmax.value = (float)max; cls.accept_utf8 = utf8; host.key_overstrike = over; }
X void type( const byte *t, int console ) { for( ; *t; t++ ) Field_CharEvent( console ? &con.input : &con.chat, *t ); }
X void paste( const char *t ) { strcpy( clip, t ); Field_CharEvent( &con.chat, 'v' - 'a' + 1 ); }
X void cursor( int at ) { con.chat.cursor = at; }
X const char *line( int console ) { return console ? con.input.buffer : con.chat.buffer; }
'''
O = tempfile.mkdtemp(prefix='h9startcfg')
open(os.path.join(O, 't.c'), 'w', encoding='latin-1').write(C)
open(os.path.join(O, 'b.bat'), 'w').write(
    '@echo off\ncall "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul 2>nul\n'
    'cd /d "%s"\ncl /nologo /LD /w /D_CRT_SECURE_NO_WARNINGS t.c /Fe:t.dll\n' % O)
r = subprocess.run(['cmd', '/d', '/c', os.path.join(O, 'b.bat')], capture_output=True, text=True, creationflags=0x08000000)
if not os.path.exists(os.path.join(O, 't.dll')):
    sys.exit(r.stdout[-3000:] + r.stderr[-500:])
L = c.CDLL(os.path.join(O, 't.dll'))
L.line.restype = L.start.restype = c.c_char_p
bad = []


def check(ok, what, got=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ': %r' % (got,)))
    if not ok:
        bad.append(what)


def typed(text, limit, utf8=1, over=0, console=0):
    L.open_line(limit, utf8, over)
    L.type(text, console)
    return L.line(console)


print('the say: line')
check(typed(b'a' * 300, 0) == b'a' * 255, 'h9_chatmax 0: the 255 bytes the line has, as before')
check(typed(b'abcdefgh', 5) == b'abcde', 'h9_chatmax 5: five letters')
check(typed(b'a' * 300, 5000) == b'a' * 255, 'more than the line has: 255')
check(typed(b'abcdefgh', 5, console=1) == b'abcdefgh', 'the console is not limited')
e = 'é'.encode()
check(typed(b'abcd' + e, 5) == b'abcd', 'a two-byte character with one byte left: not even half of it', L.line(0))
check(typed(b'abc' + e, 5) == b'abc' + e, 'the same with two bytes left: whole')
check(typed(b'abcd' + e + b'f', 5) == b'abcdf', 'a letter that fits after it is taken')
check(typed(b'abc' + '€'.encode() + '😀'.encode() + e, 5) == b'abc' + e, 'three and four bytes refused whole, then two that fit')
check(typed(b'a' * 254 + e, 0) == b'a' * 254, 'h9_chatmax 0: no half character at the end of the line either')
check(typed(b'abcd\xe9\xe9', 5, utf8=0) == b'abcd\xe9', 'one byte a character: counted as one')
L.open_line(5, 1, 0); L.paste(b'pasted text')
check(L.line(0) == b'paste', 'paste stops there too', L.line(0))
L.open_line(5, 1, 0); L.type(b'ab', 0); L.cursor(1); L.paste(b'12345')
check(L.line(0) == b'a123b', 'paste in the middle keeps what stands behind it', L.line(0))
L.open_line(5, 1, 1); L.type(b'abcde', 0); L.type(b'f', 0); L.cursor(1); L.type(b'XY', 0)
check(L.line(0) == b'aXYde', 'overstrike: over what is there, not past the end', L.line(0))
L.open_line(5, 1, 0); L.type(b'abcde', 0); L.open_line(2, 1, 0); L.type(b'xyz', 0)
check(L.line(0) == b'xy', 'a new line has the limit it is opened with')

print('the settings the game starts with')
stock = open(os.path.join(H9, 'config.stock.cfg'), 'rb').read()
own = b'//\tGenerated by Xash3D FWGS (1, a, b, c)\nvolume "0.9"\nhud_r "1"\nexec userconfig.cfg\n'
h9 = b'set con_color 190 140 255\nset hud_b 255\nset hud_g 160\nset hud_r 190\nset MP3Volume 0.060\nset volume 0.060\n'
ran = L.start(None, stock)
check(ran == b'exec config.stock.cfg\n', 'no config.cfg: the stock file', ran)
ran = L.start(b'', stock)
check(ran == b'exec config.stock.cfg\n', 'an empty config.cfg: the same', ran)
ran = L.start(own, stock)
check(ran == b'exec config.cfg\n', 'the player\'s own: it alone, nothing over it', ran)
ran = L.start(b'// This file is overwritten whenever you change your user settings in the game.\nbind "w" "+back"\nvolume "0.5"\n', stock)
check(ran == b'exec config.cfg\n' + h9, 'a stock file from an older ZIP: it runs, and has H9\'s volume and colours once', ran)
ran = L.start(None, None)
check(ran == b'exec config.cfg\n', 'another game without a stock file: as before', ran)
h = L._handle
del L
c.windll.kernel32.FreeLibrary(c.c_void_p(h))
shutil.rmtree(O, ignore_errors=True)
print('FAILED: %d' % len(bad) if bad else 'all passed')
sys.exit(1 if bad else 0)
