// H9: combat shielding as a game shows it (h9_shielding.cpp, docs\ARP_SHIELDING.txt)
#pragma once

void H9Shielding_Init();     // CHud::Init: the message H9Shld, the cvars, the bar
void H9Shielding_VidInit();  // CHud::VidInit: the last map's are gone
// StudioDrawPlayer, once a player's bones are set up: where his shell belongs this frame. walks: his legs have a sequence of their own, so he is
// on his feet and in no stunt
void H9Shielding_Player(int entindex, const void* studiohdr, const float (*bones)[3][4], const float* origin, float yaw, bool walks);
// the same for the wearer's own body in first person (cl_h9_body), before its upper part is folded away; origin: where that body is drawn
void H9Shielding_Body(const void* studiohdr, const float (*bones)[3][4], const float* origin);
void H9Shielding_Draw();     // HUD_DrawTransparentTriangles
