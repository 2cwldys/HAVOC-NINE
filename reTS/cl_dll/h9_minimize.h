// ---- H9 minimized and rolled-up windows ---------------------------------------------------------------------------------------------
// An ARP window that the server opened can be minimized: an ARP menu by the "_" in its title (the mouse works on it while the cursor is
// up), the faction, bank and rank windows by the "_" beside their X, and the newest of them by the command h9_minimize (unbound; Options,
// Controls: "Minimize the newest ARP window"). A minimized window is hidden while its server still has it open; a menu's number keys go back
// to the weapons. Tabs along the top of the screen show the minimized windows, one each with its title: a click on one (while a cursor is
// up) restores it where it was, and so does h9_restore for the newest; without a cursor the tabs name the key that frees the
// mouse (h9_freemouse.h) and the one bound to h9_restore. The
// inventory window still shows its strip of them too. The server closing one (its time ran out, it was answered elsewhere, another took
// its place) takes it off.
// Every ARP window also has a "^" left of the "_" (the inventory window and the one beside it, which have no "_", left of their X): it
// rolls the window up to its title bar where it stands, open and working, and turns to a "V" that rolls it down. h9_rollup does it to the
// newest window (the inventory and the one beside it together). A rolled-up menu does not answer its number keys until it is rolled down.
// The ARP HUD panels (h9_arphud.cpp: the server's panel with the wallet and the job, the needs, the bounties, the mech, the third HUD) have
// a "^" at the right of their title row and an "X" right of it, clicked while a cursor is up: the "^" rolls the panel up to that row, the
// "X" closes it (hidden, its rows still kept current) until h9_hud_reopen; h9_rollup leaves the panels alone. The short notices and the
// plaque have neither.
// An adventure's windows have them too: the skills, the travel vote and the talk with somebody (a server's panels "ms.*", h9_vgui.cpp) a "^", a
// "_" and an "X"; the objectives and the key list (ms/objpanel.cpp) the "^" and the "X" of a HUD panel.
// What the player leaves rolled up, closed or minimized is kept in the archived cvar cl_h9_minimized (h9min::Memo): a HUD panel by its
// title, a window by its kind and title. It holds on every server, through map changes and in later games: a panel comes up rolled up, and a window
// that comes up is minimized (to its tab) or rolled up at once, until the player rolls it down or restores it. h9_windows_reset forgets it.
// cl_h9_minimize 0: no "_", no "^", no "X" on the HUD panels, no tabs, no strip, and nothing minimized, rolled up or closed (the memo is
// kept for when it is 1 again).
// h9_minimize_all minimizes every window on the screen and rolls every HUD panel up to its title row; h9_restore_all brings all of them back. ARP's
// M menu has both under HUD options.
// h9_minimize_calc.h holds the rules (tests\minimize_test.cpp).
#pragma once

#include "h9_minimize_calc.h"

// A kind's owner: hides its window (shown false) or shows it again where it was (true); whether it is up now, for the commands; its title;
// whether it is rolled up, and rolls it up (true) or down (false). show is null for a kind that is never minimized, roll for one that is
// never rolled up.
struct H9MinOwner
{
	void (*show)(const char* id, bool shown);
	bool (*up)(const char* id);
	const char* (*title)(const char* id);
	bool (*rolled)(const char* id);
	void (*roll)(const char* id, bool rolled);
	// What is kept of it for the next time one comes up: 1 minimized, 2 rolled up. null: both
	int (*keeps)(const char* id) = nullptr;
};

// From CHud::Init: cl_h9_minimize, the commands h9_minimize, h9_rollup and h9_restore, and the tabs at the top of the screen.
void H9Min_Init();

// Each kind's owner, once, from its own Init.
void H9Min_Register(int kind, const H9MinOwner& owner);

// cl_h9_minimize is not 0.
bool H9Min_On();

// A window of that kind came up, or was shown again: it is the newest for h9_minimize and h9_rollup. id: a server panel's, "" for the others.
void H9Min_Opened(int kind, const char* id);

// It is minimized (its "_", or h9_minimize): its owner hides it. False with cl_h9_minimize 0 or a full strip: it stays as it is.
bool H9Min_Minimize(int kind, const char* id);

bool H9Min_IsMinimized(int kind, const char* id);

// Its server closed it: off the strip. A new window of the kind took its place: whatever of it was minimized is off.
void H9Min_Gone(int kind, const char* id);
void H9Min_GoneKind(int kind);

// Every frame (h9_vgui.cpp): with cl_h9_minimize 0 whatever is minimized is shown again, and whatever is rolled up is rolled down.
void H9Min_Frame();

// The strip, for the inventory window: how many there are, the title of one, and a press on one, which restores it.
int H9Min_Count();
const char* H9Min_Title(int i);
void H9Min_Restore(int i);

// A press of the left button while the cursor is up, at a point of the screen: true when it was on one of the tabs at the top, which
// restored its window.
bool H9Min_TabPress(int mx, int my);

// The memo (cl_h9_minimized): whether a key is kept under a mark (h9min::MARK_HUD, MARK_MINIMIZED, MARK_ROLLED, MARK_CLOSED), keeping or
// forgetting one, forgetting every key of one mark (h9_hud_reopen: how many), forgetting all (h9_windows_reset), and a count that changes
// whenever the memo does, for what lays itself out by it.
bool H9Min_Remembered(char mark, const char* key);
void H9Min_Remember(char mark, const char* key, bool on);
int H9Min_ForgetMark(char mark);
void H9Min_Forget();
int H9Min_MemoGen();
// ---- end H9 minimized and rolled-up windows ------------------------------------------------------------------------------------------
