// ---- H9: the team select window ------------------------------------------------------------------------------------------------------------
// On a Strategy map with the new look (cl_h9_st_ui 1) the server's side menu ("tsm.side", ts_matchmode's; on joining, on .team, after a map
// change) is drawn as the team select window (h9_teamsel_v2.h) and never as the old menu. The menu itself is still what answers: a pick is its
// number key, so a server knows nothing of this. Key 4 (auto-assign; 6 where three or four sides play) is the window's own: it answers with the smaller side's key. ESC or 0 closes.
// Other maps and modes, cl_h9_st_ui 0 and cl_h9_vgui 0 keep the old menu.
#pragma once

// From CHud::Init, after H9StTab_Init and H9StNote_Init: drawn over the Strategy window.
// "Join <name>" of the server's side menu; out is left as it is when that menu has not come
void H9TeamSel_NameFromMenu(int side, char* out, size_t cap);
void H9TeamSel_Init();
// Whether the side menu is this window's here (h9_vgui.cpp asks before it shows the menu's panel).
bool H9TeamSel_Takes(const char* menuId);
bool H9TeamSel_HasSide(); // the player is on a side
// Whether a text menu that came without its H9 panel is the side menu, for this window all the same.
bool H9TeamSel_IsSideText(const char* text);
// The window is up: it has the cursor, and the notices at the top wait.
bool H9TeamSel_IsUp();
// The side menu is there, whether or not the server's welcome text stands before it now.
bool H9TeamSel_Waits();
// Enter: auto-assign, the window's first choice; true when it was up.
bool H9TeamSel_Enter();
// The welcome text (MOTD) that comes by itself at a map's start is not shown on this window's maps: cl_h9_st_motd 1 shows it, before the window.
// Every later one was asked for (the motd command) and is shown. True: do not show this one.
bool H9TeamSel_HoldsMotd();
void H9TeamSel_NewMap();
// A left click while the cursor is up; true when it was the window's (any click while it is up).
bool H9TeamSel_Click();
// A number key; true when the window used it itself (auto-assign's, or a side the server would refuse). The menu's own keys go on to the menu.
bool H9TeamSel_TakesSlot(int slot);
// A side's emblem picture by name ("" none), as the server says or by the side's tag; and its texture at size x size, white, 0 when there is
// none. The scoreboard's heads have it where three or four sides play.
void H9TeamSel_EmblemName(int side, char* out, size_t cap);
int H9TeamSel_EmblemTexture(const char* emblem, int size);
// ---- end H9 team select ----------------------------------------------------------------------------------------------------------------------
