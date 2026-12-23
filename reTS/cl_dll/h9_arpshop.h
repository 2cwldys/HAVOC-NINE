// ---- H9 ARP shop window -------------------------------------------------------------------------------------------------------------------------
// Buying and selling at an Apollo RP salesman in one window (cl_h9_arp_ui 1): the goods on the left, the player's own things beside them, and a card
// with how many, what it comes to and the order. The server (ARP_NPCs, arp_h9_shop_window) sends it to a game whose userinfo key _h9shop is 1; every
// other game keeps the text menus.
//
// h9_arpshop_model.h reads the message H9Shop and has the layout and the rules of the clicks and keys, h9_arpshop_v2.h the drawing (both pure,
// tests\test_arpshop.cpp and tests\render_arpshop_v2.cpp), h9_arpshop.cpp the engine's part: the message, the cursor, the mouse, the keys and the
// commands "h9shop ...". The player's things are the inventory window's model, which the server fills as if that window were open.
#pragma once

// From CHud::Init: hooks H9Shop, registers _h9shop and adds the HUD element that draws the window.
void H9ArpShop_Init();

// From CHud::VidInit, by name: the window goes with the last map.
void H9ArpShop_VidInit();

// From h9_vgui.cpp with its own userinfo keys. panels: the player wants Apollo RP's menus as panels. _h9shop says 1 when this window can be drawn too.
void H9ArpShop_Tell(bool panels);

// True while the window is open and not minimized: the cursor is up and the clicks are the window's.
bool H9ArpShop_IsUp();

// Where the window lies on the screen while it is up; false when it is not.
bool H9ArpShop_Window(int& x, int& y, int& w, int& h);

// From IN_MouseEvent while the cursor is up and no VGUI window owns it: the mouse buttons as the engine sees them.
void H9ArpShop_HandleMouse(int buttons);

// From TeamFortressViewport::KeyInput: true when the window took the key (the game does not see it).
bool H9ArpShop_KeyInput(bool down, int keynum, const char* binding);
// ---- end H9 ARP shop window ----------------------------------------------------------------------------------------------------------------------
