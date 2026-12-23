/*
h9webview.h - the C interface of h9webview.dll, H9XASH's embedded web page for a server's
splash MOTD and for havoc9.org's mods pages in Browse Content (Microsoft Edge WebView2). The engine loads the DLL itself (cl_motd.c, Windows
only) and calls these by name; cl_motd.c keeps its own copy of the numbers below, so a change
here is a change there, with H9WV_API_VERSION raised.

Every call is made on the thread that owns the parent window (the game's main thread), which
pumps its messages every frame: WebView2 answers through that message loop, and so does the
status callback.
*/

#ifndef H9WEBVIEW_H
#define H9WEBVIEW_H

#define H9WV_API_VERSION 5

// what the view tells the engine; detail is ASCII
enum
{
	H9WV_READY = 1,   // the page has loaded: the view may be shown
	H9WV_FAILED,      // the page cannot be shown; detail says why
	H9WV_ESCAPE,      // ESC was pressed in the page
	H9WV_NEWWINDOW,   // the page asked for a new window; detail is its address (nothing was opened)
	H9WV_NAVIGATED,   // the page is going to detail, an address the rules allow
	H9WV_BLOCKED,     // a navigation was refused; detail is its address
	H9WV_MESSAGE      // the mods pages only: the page's message, as JSON of at most 256 characters
};

// H9WV_Open's flags
#define H9WV_NOSANDBOX  1 // Wine: --no-sandbox (Chromium's sandbox does not run under Wine)
#define H9WV_NOGPU      2 // Wine: --disable-gpu as well
#define H9WV_WINEFIX    4 // Wine: set HKCU\Software\Wine\AppDefaults\msedgewebview2.exe\Version
                          // to win8 when it is not set (DirectComposition fails at 8.1 and up)

typedef void ( *h9wv_status_fn )( int status, const char *detail, void *user );

// the page as 32-bit RGBA rows, top to bottom, handed to done() on this thread (NULL: none could be made)
typedef void ( *h9wv_snap_fn )( const void *rgba, int width, int height, void *user );

// the DLL exports these; anyone else only declares them
#ifdef H9WV_BUILD
#define H9WV_EXPORT __declspec( dllexport )
#else
#define H9WV_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

// H9WV_API_VERSION
H9WV_EXPORT int H9WV_ApiVersion( void );

// 1 when a WebView2 runtime is there to use, with its version in buf: the Fixed Version runtime
// in <this DLL's folder>\webview2\runtime when that folder has one, else the installed one
H9WV_EXPORT int H9WV_Runtime( char *buf, int size );

// 1 under Wine or Proton (ntdll exports wine_get_version), with Wine's version in buf
H9WV_EXPORT int H9WV_Wine( char *buf, int size );

// Starts a hidden view in parent (an HWND) and sends it to url. NULL, with the reason in why,
// when it cannot start; otherwise status reports what follows. user is handed back as it is.
H9WV_EXPORT void *H9WV_Open( void *parent, const char *url, int flags, h9wv_status_fn status, void *user, char *why, int whysize );

// The same for havoc9.org's mods pages and nothing else (docs\MODS_BRIDGE.txt): the view goes in with the
// ticket (43 letters, digits, - and _), may stay on https://havoc9.org/mods/ only, and that page alone may
// send messages (H9WV_MESSAGE). An address elsewhere that the player clicks is H9WV_NEWWINDOW. It keeps
// nothing: its cookies are its own and go with it.
H9WV_EXPORT void *H9WV_OpenMods( void *parent, const char *ticket, int flags, h9wv_status_fn status, void *user, char *why, int whysize );

// JSON for the mods page now in the view; dropped when it is not one of them
H9WV_EXPORT void H9WV_Answer( void *view, const char *json );

// Where the view sits, in the game's render coordinates: x, y, w, h of a render_w x render_h
// screen, scaled to the parent window's client area. visible 0 hides it.
H9WV_EXPORT void H9WV_Place( void *view, int x, int y, int w, int h, int render_w, int render_h, int visible );

// Takes the view down. No status call follows. The game's window gets the keyboard back when
// the page had it.
H9WV_EXPORT void H9WV_Close( void *view );

// A snapshot of what the page shows now, for a game that draws the page in its own frame;
// 1 when one was asked for, and done() then comes once
H9WV_EXPORT int H9WV_Snapshot( void *view, h9wv_snap_fn done, void *user );

// A script run in the page, its result not wanted. The engine builds these from numbers only.
H9WV_EXPORT void H9WV_Script( void *view, const char *script );

// A click at x, y in the page's own pixels (the snapshot's). The element under the point, or the link
// or button it sits in, is clicked as the page would click it; a new window the click asks for (a link
// aimed at a new window, or window.open) is not opened but reported, H9WV_NEWWINDOW or H9WV_BLOCKED, as
// a click in the page's own window would report it.
H9WV_EXPORT void H9WV_Click( void *view, int x, int y );

#ifdef __cplusplus
}
#endif

#endif // H9WEBVIEW_H
