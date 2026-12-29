// ---- H9 Strategy tablet ---------------------------------------------------------------------------------------------------------------------
// The Strategy menu (docs\STRATEGY.txt 15.8): on an h9_st_ map the menu key (arp_menu, M) opens it, and st_menu.amxx answers with the user message
// H9StTab, a window of tabs, live status chips and rows; the game answers "sttab pick|tab|close <serial> ..". While it is up the cursor is the
// player's, the left wrist comes up with its light (H9ArpWindow_IsUp, h9_ctxanim.cpp), and it is the same window on foot and in the commander's
// top-down view. h9_sttab_model.h and h9_sttab_ui.h are the model, the rules of the clicks and the drawing (tests\sttab_test.cpp,
// tests\render_sttab.cpp); this file is the engine's part. A game tells the server it has the window with "sttab_hello <protocol>" once Strategy's
// HELLO arrives; a game that has not said so gets the H9 VGUI text menu instead. Nothing here acts off a Strategy map.
#pragma once

// From CHud::Init: hooks H9StTab, registers cl_h9_sttab and cl_h9_sttab_state, adds the HUD element.
void H9StTab_Init();

// From CHud::VidInit: no window carries over to a new map.
void H9StTab_VidInit();

// The window is up: the cursor is the player's, the clicks and the keys are the window's.
bool H9StTab_IsUp();
bool H9StTab_MenuUp(); // the mark menu is open on its map
// Shuts it and tells the server (the match's summary comes up and wants the middle of the screen).
void H9StTab_Close();
// Its box on the screen while it is up.
bool H9StTab_Box(int& x, int& y, int& w, int& h);

// From IN_MouseEvent while the cursor is up, before the commander's view: the mouse buttons.
void H9StTab_HandleMouse(int buttons);

// From TeamFortressViewport::KeyInput: true when the window took the key. The key bound to arp_menu closes it.
bool H9StTab_KeyInput(bool down, int keynum, const char* binding);
// ---- end H9 Strategy tablet ---------------------------------------------------------------------------------------------------------------
