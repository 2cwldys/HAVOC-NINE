// ---- H9 faction window ----------------------------------------------------------------------------------------------------------
// The faction a player made or joined on an Apollo RP server, as a window: its members and its ranks, who invites a player in none, and
// founding one. The server (ARP_H9Factions, docs\ARP_FACTIONS.txt) sends the plugin-registered message H9FacWin to a game that says _h9vgui 11 and
// takes the commands "h9fac ..." back; what they may do is decided there. While the window is open the cursor is the player's.
//
// h9_faction_model.h reads the message, h9_faction_ui.h is the layout, the drawing, the clicks and the keys (both tested without the game,
// tests\test_faction.cpp), and h9_faction.cpp the engine's part: the message, a VGUI panel to draw on, the mouse and the keys.
//
// The bank window (h9_bank_ui.h: the message H9BankWin, the commands "h9bank ...") and the recruiters' rank window (h9_rank_ui.h: H9RankWin, "h9rank ...")
// have their engine's part in h9_faction.cpp too: one of the three is open at a time, and the functions below are for all of them.
#pragma once

// From CHud::Init: hooks H9FacWin, registers cl_h9_factionwin, cl_h9_faction_place (where the player has put the window) and cl_h9_faction, and adds the HUD element whose Think runs the window.
// For the bank window cl_h9_bankwin, cl_h9_bank_place and the userinfo key _h9bank; for the rank window cl_h9_rankwin, cl_h9_rank_place and _h9rank.
void H9Faction_Init();

// From CHud::VidInit, by name: the window goes with the last map. CHud::VidInit does not walk the elements of AddHudElem.
void H9Faction_VidInit();

// From h9_windows_reset: the windows are where and as large as they are at first, now and the next time.
void H9Faction_ResetPlaces();

// True while the window is open: the cursor is up and the clicks are the window's.
bool H9Faction_IsUp();

// Where the window lies on the screen while it is open; false when it is not.
bool H9Faction_Window(int& x, int& y, int& w, int& h);

// From h9_vgui.cpp with its own userinfo keys. panels: the player wants Apollo RP's menus as panels. _h9bank says 1 when he wants the bank window too (cl_h9_bankwin),
// _h9rank says 2 when he wants the rank window (cl_h9_rankwin) and h9_customvgui is not 0.
void H9Bank_Tell(bool panels);

// cl_h9_factionwin is not 0: the game says in _h9vgui that it has the window (11) and not (10).
bool H9Faction_Wanted();

// From IN_MouseEvent while the cursor is up and no VGUI window owns it: the mouse buttons as the engine sees them.
void H9Faction_HandleMouse(int buttons);

// From TeamFortressViewport::KeyInput: true when the window took the key (the game does not see it).
bool H9Faction_KeyInput(bool down, int keynum);
// ---- end H9 faction window ------------------------------------------------------------------------------------------------------
