// ---- H9 Strategy: the full-screen map in the game (h9_fullmap_v2.h draws it) ----------------------------------------------------------------------
// N (while the player has bound nothing to it) or the command h9_st_map opens and closes it, as does EXPAND on the Strategy window's Map tab. The
// cursor is free for the wheel, a drag and a click; the movement keys go on working. The Map tab draws the same square (H9FullMap_DrawTab).
#pragma once

void H9FullMap_Init();
bool H9FullMap_IsUp();
// H9StNote's op 15, the zones' names: true when it was that.
bool H9FullMap_Msg(int op, const void* buf, int size);
void H9FullMap_HandleMouse(int buttons);
// N, HOME, ESC, the wheel and the mark menu's digits; any other key stays the game's.
bool H9FullMap_KeyInput(bool down, int keynum, const char* binding);
// The Map tab: the map in its box, a pixel of it as a point of the world (false off the map), and a click on EXPAND (true: it was that; the
// window then closes and the full map opens).
void H9FullMap_DrawTab(int x, int y, int w, int h);
bool H9FullMap_TabPick(int x, int y, int w, int h, int mx, int my, float& wx, float& wy);
bool H9FullMap_TabExpand(int x, int y, int w, int h, int mx, int my);
int H9FullMap_TabPlace(int x, int y, int w, int h, int mx, int my); // the own building with supplies under the cursor on the Map tab, 0 none
bool H9FullMap_SupplyMsg(const void* buf, int size); // each H9StRadar message: true when it was about supplies only
void H9FullMap_Open();
// ---- end H9 full-screen map ----------------------------------------------------------------------------------------------------------------------
